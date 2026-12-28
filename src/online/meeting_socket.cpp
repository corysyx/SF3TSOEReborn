#include "meeting_socket.h"

#include <array>
#include <charconv>
#include <utility>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#endif

namespace sf3tsoereborn::online {

std::optional<MeetingAddress> ReadMeetingAddress(std::string_view text) {
  MeetingAddress address;
  if (text.starts_with("https://")) {
    text.remove_prefix(8);
  } else if (text.starts_with("http://")) {
    text.remove_prefix(7);
    address.secure = false;
    address.port = 80;
  }
  text = text.substr(0, text.find('/'));
  if (const size_t colon = text.find(':'); colon != text.npos) {
    const std::string_view port = text.substr(colon + 1);
    const auto read = std::from_chars(port.data(), port.data() + port.size(), address.port);
    if (read.ec != std::errc{} || read.ptr != port.data() + port.size() || !address.port) return std::nullopt;
    text = text.substr(0, colon);
  }
  address.host = text;
  if (text.empty() || text.size() > 200 ||
      text.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") != text.npos) {
    return std::nullopt;
  }
  if (!address.secure && address.host != "127.0.0.1" && address.host != "localhost") return std::nullopt;
  return address;
}

#ifdef _WIN32

MeetingSocket::~MeetingSocket() {
  Abort();
  for (void* handle : {connection_, session_}) {
    if (handle) WinHttpCloseHandle(handle);
  }
}

bool MeetingSocket::Connect(const MeetingAddress& address) {
  const std::wstring host(address.host.begin(), address.host.end());
  session_ = WinHttpOpen(L"sf3-online", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (!session_) {  // before Windows 8.1
    session_ = WinHttpOpen(L"sf3-online", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  }
  if (!session_) return false;
  WinHttpSetTimeouts(session_, 8000, 8000, 8000, 8000);
  connection_ = WinHttpConnect(session_, host.c_str(), address.port, 0);
  if (!connection_) return false;
  void* const request = WinHttpOpenRequest(connection_, L"GET", L"/play", nullptr, WINHTTP_NO_REFERER,
                                           WINHTTP_DEFAULT_ACCEPT_TYPES, address.secure ? WINHTTP_FLAG_SECURE : 0);
  if (!request) return false;
  {
    const std::lock_guard lock(mutex_);
    if (aborted_) {
      WinHttpCloseHandle(request);
      return false;
    }
    request_ = request;
  }
  DWORD status = 0, size = sizeof(status);
  void* socket = nullptr;
  if (WinHttpSetOption(request, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0) &&
      WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
      WinHttpReceiveResponse(request, nullptr) &&
      WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status,
                          &size, WINHTTP_NO_HEADER_INDEX) &&
      status == HTTP_STATUS_SWITCH_PROTOCOLS) {
    // Quiet for long is normal: pings go out, and whoever holds this ends it when no answer comes. The connection takes the
    // time from the request; set again on it in case it doesn't.
    DWORD forever = 0x7FFFFFFF;
    WinHttpSetOption(request, WINHTTP_OPTION_RECEIVE_TIMEOUT, &forever, sizeof(forever));
    socket = WinHttpWebSocketCompleteUpgrade(request, 0);
    if (socket) WinHttpSetOption(socket, WINHTTP_OPTION_RECEIVE_TIMEOUT, &forever, sizeof(forever));
  }
  const std::lock_guard lock(mutex_);
  if (void* const done = std::exchange(request_, nullptr)) WinHttpCloseHandle(done);
  if (socket && aborted_) {
    WinHttpCloseHandle(socket);
    socket = nullptr;
  }
  socket_ = socket;
  return socket_ != nullptr;
}

std::optional<std::string> MeetingSocket::Receive() {
  void* socket;
  {
    const std::lock_guard lock(mutex_);
    socket = socket_;
  }
  if (!socket) return std::nullopt;
  std::string text;
  for (;;) {
    std::array<char, 4096> part;
    DWORD size = 0;
    WINHTTP_WEB_SOCKET_BUFFER_TYPE type{};
    if (WinHttpWebSocketReceive(socket, part.data(), DWORD(part.size()), &size, &type) != NO_ERROR) return std::nullopt;
    if (type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) return std::nullopt;
    text.append(part.data(), size);
    if (text.size() > 64 * 1024) return std::nullopt;
    if (type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE) return text;
  }
}

bool MeetingSocket::Send(std::string_view text) {
  const std::lock_guard lock(mutex_);
  return socket_ && WinHttpWebSocketSend(socket_, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, const_cast<char*>(text.data()),
                                         DWORD(text.size())) == NO_ERROR;
}

void MeetingSocket::Goodbye() {
  const std::lock_guard lock(mutex_);
  aborted_ = true;
  if (socket_) WinHttpWebSocketShutdown(socket_, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, nullptr, 0);
  if (void* const request = std::exchange(request_, nullptr)) WinHttpCloseHandle(request);
}

void MeetingSocket::Abort() {
  const std::lock_guard lock(mutex_);
  aborted_ = true;
  for (void** handle : {&socket_, &request_}) {
    if (void* const open = std::exchange(*handle, nullptr)) WinHttpCloseHandle(open);
  }
}

#else

MeetingSocket::~MeetingSocket() = default;
bool MeetingSocket::Connect(const MeetingAddress&) { return false; }
std::optional<std::string> MeetingSocket::Receive() { return std::nullopt; }
bool MeetingSocket::Send(std::string_view) { return false; }
void MeetingSocket::Goodbye() { aborted_ = true; }
void MeetingSocket::Abort() { aborted_ = true; }

#endif

}  // namespace sf3tsoereborn::online
