# HNK Desktop Widgets 项目架构

## 1. 程序由哪些部分组成

HNK Desktop Widgets 在同一个进程里运行两种窗口。**WinUI 3 管理窗口**负责显示运行状态和提供操作入口。**原生 Win32 小组件窗口**负责接收桌面交互，每个组件有独立的 `HWND`，并通过 Direct2D 和 DirectWrite 绘制。默认启动时钟和香港天气两个窗口。系统监视器已注册，可通过配置创建，目前只显示采样间隔。

| 项目 | 职责 | 源码依赖 |
| --- | --- | --- |
| `App` | WinUI 3 管理界面和程序启动入口 | Core、Widgets，链接四个静态库 |
| `Core` | 默认配置、工厂注册、组件生命周期和窗口消息调度 | Platform、Rendering |
| `Platform` | Win32 窗口、显示器、输入和 DWM 窗口属性 | Windows API |
| `Rendering` | 图形设备、交换链、二维绘制、文字格式和窗口合成 | Windows 图形 API、C++/WinRT |
| `Widgets` | 时钟、天气、系统监视器的业务状态和内容布局 | Core、Rendering，天气另用 WinHTTP |
| `Tests` | 控制台测试入口，覆盖逻辑、联网取数和窗口行为 | 链接四个静态库 |

解决方案使用 MSBuild，目标为 x64，支持 Debug 和 Release。共享构建设置采用 C++20、MSVC v145 和 Windows SDK 10.0.26100.0。App 通过 NuGet 引用 Windows App SDK 和 C++/WinRT，以非打包、依赖已安装运行时的方式运行。Rendering 也使用 C++/WinRT，通过它调用系统的 `Windows.UI.Composition`。

## 2. 从启动到关闭

1. `App::OnLaunched` 创建 `core::Application`，调用 `RegisterBuiltInWidgets` 注册三种内置组件，然后调用 `Application::Start`。即使原生宿主启动抛出异常，管理窗口仍会打开并展示错误状态。
2. `Application::Start` 创建消息窗口，读取 `Configuration::LoadDefault`，交由 `WidgetManager` 创建组件。管理器让 `WidgetRegistry` 按配置中的 `type` 调用工厂，每条配置产生一个 `Widget` 对象和一个 `WidgetWindow`。
3. `WidgetWindow` 创建 Win32 窗口和绘图资源，绑定重绘与定时回调，再调用组件的 `Attach`。管理器随后显示各窗口。默认时钟靠主屏工作区右下角，天气优先放在时钟左侧，空间不足时尝试放在上方。
4. 管理窗口可以按类型显示或隐藏组件、切换命中穿透并设置全局亚克力。隐藏会保留窗口和组件对象。右键菜单关闭时，宿主把组件 ID 加入待销毁列表，由 `Application` 向自己的 `HWND_MESSAGE` 窗口投递消息，在当前窗口回调返回后再销毁对应对象。
5. 管理窗口关闭时调用 `Application::Stop`。宿主清理计时器和回调，调用组件的 `Detach`，再释放绘图、合成及 Win32 窗口资源。天气和合成线程分别在各自的清理路径中等待退出。

## 3. 各模块的类和数据类型

下文的文件链接指向实现文件或类型声明。WinUI 生成的代码通过其手写入口说明。

### App · WinUI 管理界面

| 类型 | 职责与实现技术 |
| --- | --- |
| [`App`](src/HNKDesktopWidgets.App/App.xaml.cpp) | WinUI 应用入口。通过 `std::unique_ptr` 持有核心宿主，注册内置组件，调用 `winrt::make_self<MainWindow>` 创建并激活管理窗口。 |
| [`MainWindow`](src/HNKDesktopWidgets.App/MainWindow.xaml.cpp) | 连接 XAML 控件和宿主命令。通过非拥有的 `Application*` 访问宿主，每 500 ms 用 WinUI `DispatcherTimer` 更新状态。用 `Frame::Navigate` 打开两个页面，关闭时停止计时器和宿主。 |
| [`SettingsPage`](src/HNKDesktopWidgets.App/SettingsPage.xaml.cpp) | 调用 `InitializeComponent` 加载 XAML，向文本控件填入部署、运行时及绘图技术说明。 |
| [`WidgetEditor`](src/HNKDesktopWidgets.App/WidgetEditor.xaml.cpp) | 读取 `LoadDefault()` 生成的配置并展示为文本。页面目前只读，展示的是默认配置。 |

`AppT<App>`、`MainWindowT<MainWindow>` 等生成基类以实现类型为模板参数。这个写法属于 CRTP（派生类把自身类型传给基类模板），用于把手写实现接入 C++/WinRT 生成的框架代码。三个带 IDL 的窗口或页面还各有一个同名的 `factory_implementation` 结构体，将生成的 WinRT 工厂接到对应的 `implementation` 类型。

### Core · 配置、调度与生命周期

| 类型 | 职责与实现技术 |
| --- | --- |
| [`Application`](src/HNKDesktopWidgets.Core/Application.cpp) | 核心宿主门面，向 App 暴露启动、停止、可见性、穿透和背景控制。用 Win32 消息窗口延迟处理关闭请求，并用 `std::filesystem`、`std::ofstream` 将状态快照写到可执行文件旁的 `hnkdesktopwidgets-verify.log`。 |
| [`Application::State`](src/HNKDesktopWidgets.Core/Application.cpp) | 私有实现状态，持有注册表、管理器、消息窗口、待关闭 ID 和错误信息。通过头文件中的前置声明与 `unique_ptr<State>` 实现 PImpl，把这些细节留在实现文件。 |
| [`Configuration`](src/HNKDesktopWidgets.Core/Configuration.cpp) | 按值保存全局外观和组件配置列表。静态工厂 `LoadDefault` 在代码中构造时钟和天气配置，并调用 Platform 计算工作区位置。 |
| [`WidgetConfiguration`、`AcrylicSettings`](src/HNKDesktopWidgets.Core/Configuration.h) | 前者保存 ID、类型、窗口位置、时钟格式、天气位置及刷新间隔等参数。后者保存亚克力开关、着色和纯色背景。每个窗口通过 `std::optional<AcrylicSettings>` 选择继承全局配置或整体覆盖它，`ResolveAcrylic` 实现该规则。 |
| [`WidgetRegistry`](src/HNKDesktopWidgets.Core/WidgetRegistry.cpp) | 使用 `std::unordered_map` 将类型字符串映射到工厂，工厂类型为 `std::function<std::unique_ptr<Widget>(const WidgetConfiguration&)>`。重复注册或创建未知类型时抛出 `std::invalid_argument`。 |
| [`WidgetManager`](src/HNKDesktopWidgets.Core/WidgetManager.cpp) | 持有 `std::vector<std::unique_ptr<WidgetWindow>>`，批量加载、显示或停止窗口，按类型切换可见性和穿透，按 ID 销毁。用 C++20 的 `std::erase_if` 移除待销毁窗口。 |
| [`WidgetWindow`](src/HNKDesktopWidgets.Core/WidgetWindow.cpp) | 单组件宿主，独占组件、平台窗口、输入状态及各绘图对象。处理 `WM_TIMER`、`WM_PAINT`、`WM_SIZE`、`WM_DPICHANGED`、右键菜单和自定义消息，负责应用背景并调用具体组件的 `Paint`。 |
| [`Widget`](src/HNKDesktopWidgets.Core/Widget.h) | 抽象基类。通过纯虚函数定义类型、状态文本、挂接、定时更新和绘制接口，并提供虚析构函数。通过 `std::function<void()>` 回调向宿主请求重绘或调整定时器。 |
| [`WidgetMenuItem`](src/HNKDesktopWidgets.Core/Widget.h) | 携带菜单命令 ID、标题和勾选状态。宿主把组件提供的菜单项与通用的穿透、隐藏和关闭命令合并。 |
| [`WidgetHostStatus`](src/HNKDesktopWidgets.Core/WidgetWindow.h) | 单个窗口的诊断快照，记录句柄、样式、可见性、渲染资源状态、显示文本、重绘次数和错误，供管理界面和日志读取。 |

### Platform · 原生窗口与桌面交互

| 类型或模块 | 职责与实现技术 |
| --- | --- |
| [`Win32Window`](src/HNKDesktopWidgets.Platform/Win32Window.cpp) | 注册 Win32 窗口类，通过 `CreateWindowExW` 创建无父窗口的顶层工具窗口，通过析构函数销毁句柄。使用 `WS_POPUP`、`WS_THICKFRAME`、`WS_EX_TOOLWINDOW` 和 `WS_EX_NOREDIRECTIONBITMAP`，窗口默认非置顶。静态 `WndProc` 在 `WM_NCCREATE` 中把实例指针写入 `GWLP_USERDATA`，后续据此分发给实例和宿主回调。 |
| [`InputManager`](src/HNKDesktopWidgets.Platform/InputManager.cpp) | 读取传入的 `WM_MOUSEMOVE`、`WM_LBUTTONDOWN` 和 `WM_LBUTTONUP`，记录鼠标坐标与左键状态。拖动、缩放和穿透由 `Win32Window` 的非客户区命中测试负责。 |
| [`MonitorInfo`、`MonitorManager`](src/HNKDesktopWidgets.Platform/MonitorManager.cpp) | `MonitorManager` 是函数模块。`EnumerateMonitors` 调用 `EnumDisplayMonitors`、`GetMonitorInfoW` 和 `GetDpiForMonitor`，将边界、工作区、DPI 和主屏标志保存到 `MonitorInfo`。 |
| [`DesktopIntegration`](src/HNKDesktopWidgets.Platform/DesktopIntegration.cpp) | 函数模块。`PlaceOnPrimaryWorkArea` 选取显示器工作区，通过 `MulDiv` 按 96 DPI 基准缩放尺寸和边距，再计算右下角坐标。 |
| [`SystemBackdrop`、`SystemBackdropResult`](src/HNKDesktopWidgets.Platform/SystemBackdrop.cpp) | 函数模块和结果类型。动态调用 `RtlGetVersion` 检查系统构建号，并读取用户的透明效果设置。通过 `DwmSetWindowAttribute` 配置宿主背景采样、系统背景类型和圆角，调用 `DwmExtendFrameIntoClientArea` 设置边框延伸。最终是否启用模糊由宿主结合合成状态计算。 |

`WM_NCHITTEST` 根据光标位置返回边角或边缘的缩放值，中央返回 `HTCAPTION` 以支持拖动。穿透开关使其返回 `HTTRANSPARENT`，属于 Win32 命中测试机制，整个窗口共用这个开关。`WM_MOUSEACTIVATE` 返回 `MA_NOACTIVATE`。项目清单声明 `PerMonitorV2`，窗口在收到 `WM_DPICHANGED` 时使用系统建议的新矩形。

### Rendering · 图形资源、文字与合成

| 类型 | 职责与实现技术 |
| --- | --- |
| [`CompositionManager`](src/HNKDesktopWidgets.Rendering/CompositionManager.cpp) | 每个窗口各有一个实例，创建 D3D11 设备、DXGI 交换链、Direct2D 设备上下文和目标位图。负责提交帧、调整缓冲尺寸，并启动合成线程，把背景和交换链挂到该窗口的视觉树。 |
| [`CompositionManager::CompositionState`](src/HNKDesktopWidgets.Rendering/CompositionManager.cpp) | 私有实现状态，保存合成线程、原子线程 ID 和线程捕获的错误。`CompositionManager` 使用 `PostThreadMessageW` 传递尺寸更新和退出消息，并在析构时 `join`。 |
| [`BackdropBlurEffect`](src/HNKDesktopWidgets.Rendering/CompositionManager.cpp) | 内部效果适配器。继承 WRL 的 `RuntimeClass` 模板，暴露 `IGraphicsEffect`、`IGraphicsEffectSource` 和 `IGraphicsEffectD2D1Interop`，把 Direct2D 高斯模糊的效果 ID、输入和参数交给 Windows Composition。 |
| [`D2DRenderer`、`DrawColor`、`TextTone`](src/HNKDesktopWidgets.Rendering/D2DRenderer.h) | 包装 Direct2D 的开始绘制、清屏、矩形、椭圆、线条、文字和结束绘制操作。复用实色画刷。颜色结构体保存 RGB，`enum class TextTone` 选择主色、次色或强调色。 |
| [`DirectWriteRenderer`](src/HNKDesktopWidgets.Rendering/DirectWriteRenderer.cpp) | 创建共享 DirectWrite 工厂，持有大号数字、标题、时间、说明和详情等文字格式及省略号对象。格式决定字号、字重、对齐和截断，实际文字绘制由 `D2DRenderer` 使用这些格式完成。 |

### Widgets · 业务数据与内容布局

| 类型或模块 | 职责与实现技术 |
| --- | --- |
| [`ClockWidget`](src/HNKDesktopWidgets.Widgets/ClockWidget.cpp) | 使用 `std::chrono::system_clock`、`localtime_s` 和 `wcsftime` 格式化本地时间、星期和日期。根据当前格式对齐下一秒或下一分钟，只在格式化后的字段变化时请求重绘。右键菜单可切换 12/24 小时制和秒数显示。 |
| [`ClockPresentation`、`ClockText`](src/HNKDesktopWidgets.Widgets/ClockWidget.h) | 前者保存格式和显示选项，后者保存格式化结果。独立函数 `FormatClock` 接受给定的 `std::tm`，便于直接测试格式逻辑。 |
| [`WeatherWidget`](src/HNKDesktopWidgets.Widgets/WeatherWidget.cpp) | 启动后台取数，处理定时或手动刷新，以及加载、失败、实时与示例状态的显示。天气代码通过内部 `enum class IconKind` 映射到图标类别，再用 Direct2D 基本图形画出天气图标。 |
| [`WeatherWidget::FetchState`](src/HNKDesktopWidgets.Widgets/WeatherWidget.cpp) | 保存线程、目标窗口、WinHTTP 会话、待应用数据和请求代次。用 `std::shared_ptr` 让窗口对象与后台线程持有状态，用 `std::mutex` 和 `std::lock_guard` 保护共享字段，通过代次过滤失效结果。 |
| [`WeatherData`、`WeatherReading`](src/HNKDesktopWidgets.Widgets/WeatherData.h) | 函数模块和读数结构体。模块用 WinHTTP 发 HTTPS 请求，通过针对响应字段编写的字符串解析提取 Open‑Meteo JSON，并提供天气代码映射和本地示例数据。读数保存位置、温度、体感、湿度、风速及字段是否存在。 |
| [`InternetHandle`、`HttpResponse`](src/HNKDesktopWidgets.Widgets/WeatherData.cpp) | 内部辅助类型。前者用 RAII 管理 WinHTTP 连接和请求句柄，禁用复制并允许移动，析构时调用 `WinHttpCloseHandle`。后者保存 HTTP 状态码和响应正文。 |
| [`SystemMonitorWidget`](src/HNKDesktopWidgets.Widgets/SystemMonitorWidget.cpp) | 用 `std::chrono::steady_clock` 衡量采样间隔，绘制标题和间隔文字。当前尚未接入 CPU、内存或 GPU 数据。 |
| [`RegisterBuiltInWidgets`](src/HNKDesktopWidgets.Widgets/BuiltInWidgets.cpp) | 注册函数，通过 lambda 和 `std::make_unique` 为三种内置类型提供工厂。具体组件依赖 Core 的 `Widget` 接口，Core 通过注册表创建实例。 |

## 4. 一帧如何显示到桌面

1. **Direct3D 11 提供设备。** `CompositionManager` 调用 `D3D11CreateDevice`，启用 BGRA 支持，优先用硬件设备，失败后改用 WARP 软件设备。组件通过 Direct2D 绘制二维界面，D3D11 为交换链和 Direct2D 提供底层图形设备。
2. **DXGI 提供缓冲区。** `CreateSwapChainForComposition` 创建 BGRA 双缓冲交换链，使用 `FLIP_SEQUENTIAL` 和预乘 Alpha。Direct2D 用 `CreateBitmapFromDxgiSurface` 将交换链缓冲包装成可绘制目标。
3. **Direct2D 与 DirectWrite 生成像素。** 窗口收到 `WM_PAINT` 后调用 `BeginDraw`，绘制背景及着色，再调用 `Widget::Paint`。组件决定内容的位置和尺寸，DirectWrite 提供排版格式，Direct2D 绘制文字与图形。`EndDraw` 结束绘制，交换链以 `Present(1, 0)` 提交。
4. **Windows Composition 合成窗口。** 每个组件的合成线程初始化 STA 和 DispatcherQueue，用 `ICompositorDesktopInterop` 将 `DesktopWindowTarget` 关联到原生 HWND。视觉树底层是 `CreateHostBackdropBrush` 采样并经高斯模糊的背景，上层是承载交换链的视觉对象。背景和内容分层使文字保持清晰。
5. **DWM 配合提供背景采样。** Platform 设置 `DWMWA_USE_HOSTBACKDROPBRUSH`，将 DWM 的系统背景类型设为 `DWMSBT_NONE`。在系统支持、开启亚克力且合成成功时，内容层以透明色清屏并加半透明着色，露出下层模糊效果。关闭亚克力或系统条件不满足时，内容层使用配置中的纯色。当前若系统条件满足但合成初始化失败，宿主会记录错误，且该分支仍以透明色清屏。

调整窗口尺寸时，`WM_SIZE` 触发 `ResizeBuffers`。代码先解除 Direct2D 对旧缓冲的引用，重建目标位图，再向合成线程发送视觉尺寸更新。源码中的状态和日志仍使用 `dcomp` 字样，实际创建视觉树的 API 是 `Windows.UI.Composition`。其中 `HasComposition()` 表示内部合成状态已创建，`HasBlurBackdrop()` 才表示背景与内容视觉已挂接。

## 5. 定时和后台数据如何触发重绘

- **时钟路径。** `WM_TIMER` 或 `WM_TIMECHANGE` → `ClockWidget::OnTimer` → 比较时间、星期、日期 → `RequestRedraw` → `InvalidateRect` → Windows 安排 `WM_PAINT`。宿主每次更新后按组件返回的延迟重新安排定时器。
- **天气路径。** `Attach`、定时器或手动刷新 → `StartFetch` → 后台线程按地点查询坐标，或直接使用配置坐标，再查询当前天气 → 在线程状态里保存结果 → 向窗口投递 `Widget::AsyncUpdateMessage`（`WM_APP + 30`）→ UI 线程调用 `OnAsyncUpdate` → 显示摘要变化时请求重绘。默认间隔 10 分钟，最短 1 分钟。示例模式直接使用本地数据。
- **线程边界。** 天气线程负责 HTTP 和解析，UI 线程负责更新组件的显示状态和画交换链内容，合成线程负责视觉树。天气取消时递增代次、关闭已发布的 WinHTTP 会话并等待线程退出。合成就绪后通过 `WM_APP + 22` 通知宿主更新背景状态。

管理窗口的 500 ms 状态刷新、组件自己的定时器和 `WM_PAINT` 各自有独立触发条件。绘制随窗口消息发生，程序没有持续提交帧的渲染循环。

## 6. 在代码里识别这些 C++ 写法

- **运行时多态。** `WidgetWindow` 只持有 `unique_ptr<Widget>`，调用 `Paint` 等虚函数时会进入实际组件的 `override` 实现。三个内置组件用 `final` 禁止继续派生。
- **所有权与 RAII。** `std::move` 在工厂、管理器和窗口之间转移对象所有权。Win32 句柄由包装类或宿主关闭，COM 接口主要由 `Microsoft::WRL::ComPtr` 和 `winrt::com_ptr` 管理引用计数。
- **回调与可选结果。** 捕获 `this` 的 lambda 把组件重绘、窗口消息和菜单命令接到宿主；`std::optional<LRESULT>` 区分已处理（包括返回 0）与继续交给 `DefWindowProcW` 的消息。
- **字符串与视图。** `std::wstring` 持有传给 Win32 和 DirectWrite 的宽字符文本，`std::wstring_view` 用于无需复制的类型查询和文本参数。视图借用原字符串的存储，跨生命周期保存时需要拷贝成拥有数据的字符串。
- **错误边界。** 图形层将失败的 `HRESULT` 转成带调用位置的 `std::runtime_error`。窗口宿主在绘制、合成和尺寸更新路径记录错误，天气数据层将请求或解析失败转成可展示的 `WeatherReading`。

## 7. 扩展组件与验证入口

新增内置组件时，可以实现一个 `Widget` 子类，让它负责数据更新和 `Paint` 布局，再在 `RegisterBuiltInWidgets` 中登记工厂。如果需要随程序启动，为它在 `Configuration::LoadDefault` 中加入配置。窗口、定时、背景和合成由现有宿主提供。管理窗口当前的快捷按钮针对时钟和天气编写，给新组件增加同类按钮需要修改 XAML 和事件处理。编辑器尚未写回配置，项目也尚未提供插件加载器。

[`WidgetTests.cpp`](tests/WidgetTests.cpp) 包含配置继承、工厂注册、时钟格式、重复数据的重绘行为及天气解析测试。它还会请求实时天气并创建实际组件窗口，检查窗口独立性、显隐、命中测试和关闭。运行完整测试需要能访问 Open‑Meteo 的网络和可用的 Windows 桌面会话。
