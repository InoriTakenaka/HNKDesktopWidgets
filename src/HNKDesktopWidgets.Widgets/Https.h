#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>

#include <stdexcept>
#include <string>

#pragma comment(lib, "winhttp.lib")

namespace mw::widgets {

	class InternetHandle {
	public:
		InternetHandle() = default;
		explicit InternetHandle(HINTERNET value)
		    : value_(value) {
		}
		~InternetHandle() {
			reset();
		}
		InternetHandle(const InternetHandle&) = delete;
		InternetHandle& operator=(const InternetHandle&) = delete;
		InternetHandle(InternetHandle&& other) noexcept
		    : value_(other.value_) {
			other.value_ = nullptr;
		}
		InternetHandle& operator=(InternetHandle&& other) noexcept {
			if (this != &other) {
				reset();
				value_ = other.value_;
				other.value_ = nullptr;
			}
			return *this;
		}

		HINTERNET get() const noexcept { return value_; }
		explicit operator bool() const noexcept { return value_ != nullptr; }
		void reset(HINTERNET value = nullptr) {
			if (value_ != nullptr) {
				WinHttpCloseHandle(value_);
			}
			value_ = value;
		}

	private:
		HINTERNET value_ = nullptr;
	};

	struct HttpResponse {
		DWORD status = 0;
		std::string body;
	};

	inline HttpResponse HttpGet(HINTERNET session, const wchar_t* host, const std::wstring& path) {
		if (session == nullptr) {
			throw std::runtime_error("WinHTTP session is not open");
		}
		InternetHandle connection(WinHttpConnect(session, host, INTERNET_DEFAULT_HTTPS_PORT, 0));
		if (!connection) {
			throw std::runtime_error("WinHttpConnect failed (" + std::to_string(GetLastError()) + ")");
		}
		InternetHandle request(WinHttpOpenRequest(
		    connection.get(),
		    L"GET",
		    path.c_str(),
		    nullptr,
		    WINHTTP_NO_REFERER,
		    WINHTTP_DEFAULT_ACCEPT_TYPES,
		    WINHTTP_FLAG_SECURE));
		if (!request) {
			throw std::runtime_error("WinHttpOpenRequest failed (" + std::to_string(GetLastError()) + ")");
		}
		if (WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) == FALSE) {
			throw std::runtime_error("WinHttpSendRequest failed (" + std::to_string(GetLastError()) + ")");
		}
		if (WinHttpReceiveResponse(request.get(), nullptr) == FALSE) {
			throw std::runtime_error("WinHttpReceiveResponse failed (" + std::to_string(GetLastError()) + ")");
		}

		HttpResponse response;
		DWORD statusSize = sizeof(response.status);
		if (WinHttpQueryHeaders(
		        request.get(),
		        WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
		        WINHTTP_HEADER_NAME_BY_INDEX,
		        &response.status,
		        &statusSize,
		        WINHTTP_NO_HEADER_INDEX)
		    == FALSE) {
			throw std::runtime_error("WinHttpQueryHeaders failed (" + std::to_string(GetLastError()) + ")");
		}

		// WinHttpQueryDataAvailable can fail with E_ABORT on HTTP/2 responses.
		// Reading fixed-size chunks stops cleanly when a chunk comes back empty.
		for (;;) {
			char chunk[8192]{};
			DWORD read = 0;
			if (WinHttpReadData(request.get(), chunk, sizeof(chunk), &read) == FALSE) {
				throw std::runtime_error("WinHttpReadData failed (" + std::to_string(GetLastError()) + ") after HTTP " + std::to_string(response.status));
			}
			if (read == 0) {
				break;
			}
			if (response.body.size() + read > 1024u * 1024u) {
				throw std::runtime_error("HTTPS response is too large");
			}
			response.body.append(chunk, chunk + read);
		}
		return response;
	}

}
