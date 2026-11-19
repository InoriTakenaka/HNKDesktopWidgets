@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
set "PROJECT=src\HNKDesktopWidgets.App\HNKDesktopWidgets.App.vcxproj"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :missing
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.Component.MSBuild Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find MSBuild\Current\Bin\amd64\MSBuild.exe`) do set "PUBLISH_MSBUILD=%%I"
if not defined PUBLISH_MSBUILD goto :missing

set "RUN_ID=%RANDOM%-%RANDOM%"
set "STAGE=%CD%\build\obj\publish-%RUN_ID%"
set "DEST=%CD%\build\Release-x64-%RUN_ID%"
if exist "%STAGE%" goto :failed
if exist "%DEST%" goto :failed
mkdir "%STAGE%" || goto :failed
set "TARGETS=%STAGE%\NoSymbols.targets"
> "%TARGETS%" echo ^<Project^>^<ItemDefinitionGroup^>^<ClCompile^>^<DebugInformationFormat^>None^</DebugInformationFormat^>^</ClCompile^>^<Link^>^<GenerateDebugInformation^>false^</GenerateDebugInformation^>^</Link^>^</ItemDefinitionGroup^>^</Project^>

"%PUBLISH_MSBUILD%" "%PROJECT%" /restore /m /nr:false /nologo /p:Configuration=Release /p:Platform=x64 /p:WindowsAppSDKSelfContained=false "/p:OutDir=%STAGE%\out" "/p:ForceImportAfterCppTargets=%TARGETS%"
if errorlevel 1 goto :failed
for %%F in (HNKDesktopWidgets.exe HNKDesktopWidgets.pri Microsoft.WindowsAppRuntime.Bootstrap.dll) do if not exist "%STAGE%\out\%%F" goto :failed

robocopy "%STAGE%\out" "%DEST%" /E /R:2 /W:1 /XF *.pdb *.lib *.exp *.idb *.ilk *test*.exe /NFL /NDL /NJH /NJS
if errorlevel 8 goto :failed
rmdir /s /q "%STAGE%"
echo Release folder: "%DEST%"
echo Copy the entire Release folder. Target prerequisites: Windows App Runtime 2.6.5 x64 and Visual C++ v14 Redistributable x64.
popd
exit /b 0

:missing
echo Visual Studio with MSBuild and the Desktop development with C++ workload is required. 1>&2
goto :failed

:failed
echo Publish failed. Inspect the build output above. 1>&2
popd
exit /b 1
