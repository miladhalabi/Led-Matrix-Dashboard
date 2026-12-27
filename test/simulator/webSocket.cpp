#include "webSocket.h"
#include <cstdint>
#include <netdb.h>
#include <poll.h>
#include <random>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

namespace
{
  const size_t MAX_MESSAGE = 1 << 20;

  int connectTo(const Address &address)
  {
    addrinfo hints{}, *list = nullptr;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(address.host.c_str(), address.port.c_str(), &hints, &list) != 0)
      return -1;
    int s = -1;
    for (addrinfo *a = list; a && s < 0; a = a->ai_next)
    {
      s = ::socket(a->ai_family, a->ai_socktype, a->ai_protocol);
      if (s < 0)
        continue;
      const timeval limit{5, 0};
      setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit));
      setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof(limit));
      if (connect(s, a->ai_addr, a->ai_addrlen) != 0)
      {
        ::close(s);
        s = -1;
      }
    }
    freeaddrinfo(list);
    return s;
  }

  bool sendAll(int s, const std::string &data)
  {
    for (size_t done = 0; done < data.size();)
    {
      const ssize_t n = ::send(s, data.data() + done, data.size() - done, MSG_NOSIGNAL);
      if (n <= 0)
        return false;
      done += (size_t)n;
    }
    return true;
  }

  // Reads up to the empty line after the HTTP headers. Returns the status; the rest stays in `in`.
  int readHead(int s, std::string &in)
  {
    size_t end;
    while ((end = in.find("\r\n\r\n")) == std::string::npos)
    {
      char part[2048];
      const ssize_t n = recv(s, part, sizeof(part), 0);
      if (n <= 0 || in.size() > 65536)
        return 0;
      in.append(part, (size_t)n);
    }
    const int status = in.compare(0, 5, "HTTP/") == 0 && in.size() > 12 ? atoi(in.c_str() + 9) : 0;
    in.erase(0, end + 4);
    return status;
  }

  std::string base64(const uint8_t *data, size_t length)
  {
    static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t i = 0; i < length; i += 3)
    {
      const uint32_t three = (uint32_t)data[i] << 16 | (i + 1 < length ? data[i + 1] << 8 : 0) | (i + 2 < length ? data[i + 2] : 0);
      out += letters[three >> 18];
      out += letters[three >> 12 & 63];
      out += i + 1 < length ? letters[three >> 6 & 63] : '=';
      out += i + 2 < length ? letters[three & 63] : '=';
    }
    return out;
  }
}

bool readAddress(const std::string &url, Address &address)
{
  if (url.compare(0, 7, "http://") != 0)
    return false;
  std::string rest = url.substr(7);
  if (!rest.empty() && rest.back() == '/')
    rest.pop_back();
  const size_t colon = rest.find(':');
  address.host = rest.substr(0, colon);
  address.port = colon == std::string::npos ? "80" : rest.substr(colon + 1);
  return !address.host.empty() && !address.port.empty() && rest.find_first_of("/ \r\n") == std::string::npos;
}

int httpPost(const Address &address, const std::string &path, const std::string &json, std::string &answer)
{
  answer.clear();
  const int s = connectTo(address);
  if (s < 0)
    return 0;
  sendAll(s, "POST " + path + " HTTP/1.0\r\nHost: " + address.host + ":" + address.port + "\r\nContent-Type: application/json\r\nContent-Length: " +
                 std::to_string(json.size()) + "\r\nConnection: close\r\n\r\n" + json);
  const int status = readHead(s, answer);
  char part[2048];
  for (ssize_t n; status && answer.size() < MAX_MESSAGE && (n = recv(s, part, sizeof(part), 0)) > 0;)
    answer.append(part, (size_t)n);
  ::close(s);
  return status;
}

bool WebSocket::open(const Address &address, const std::string &path)
{
  close();
  socket_ = connectTo(address);
  if (socket_ < 0)
    return false;
  uint8_t key[16];
  std::random_device random;
  for (uint8_t &b : key)
    b = (uint8_t)random();
  sendAll(socket_, "GET " + path + " HTTP/1.1\r\nHost: " + address.host + ":" + address.port + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: " +
                       base64(key, sizeof(key)) + "\r\n\r\n");
  if (readHead(socket_, in_) != 101)
    close();
  return socket_ >= 0;
}

bool WebSocket::send(int opcode, const void *data, size_t length)
{
  if (socket_ < 0)
    return false;
  std::string out(1, (char)(0x80 | opcode));
  if (length < 126)
  {
    out += (char)(0x80 | length);
  }
  else
  {
    out += (char)(0x80 | (length < 65536 ? 126 : 127));
    for (int shift = length < 65536 ? 8 : 56; shift >= 0; shift -= 8)
      out += (char)((uint64_t)length >> shift);
  }
  static std::mt19937 random{std::random_device{}()};
  char mask[4];
  for (char &m : mask)
    m = (char)random();
  out.append(mask, 4);
  for (size_t i = 0; i < length; i++)
    out += (char)(((const char *)data)[i] ^ mask[i % 4]);
  if (sendAll(socket_, out))
    return true;
  close();
  return false;
}

// Takes one whole frame out of `in_`, if there is one.
bool WebSocket::frame(int &opcode, bool &last, std::string &data)
{
  const auto at = [this](size_t i) { return (uint8_t)in_[i]; };
  if (in_.size() < 2)
    return false;
  uint64_t length = at(1) & 127;
  size_t head = 2;
  if (length >= 126)
  {
    const size_t bytes = length == 126 ? 2 : 8;
    if (in_.size() < head + bytes)
      return false;
    length = 0;
    for (size_t i = 0; i < bytes; i++)
      length = length << 8 | at(head++);
  }
  if (length > MAX_MESSAGE || (at(1) & 128)) // too long, or masked, which a server must not do
  {
    close();
    return false;
  }
  if (in_.size() < head + length)
    return false;
  opcode = at(0) & 15;
  last = at(0) & 128;
  data = in_.substr(head, (size_t)length);
  in_.erase(0, head + (size_t)length);
  return true;
}

WebSocket::Got WebSocket::receive(std::string &message, int waitMs)
{
  bool waited = false;
  while (socket_ >= 0)
  {
    int opcode;
    bool last;
    std::string data;
    if (frame(opcode, last, data))
    {
      if (opcode == 8)
        close();
      else if (opcode == 9)
        send(10, data.data(), data.size());
      else if (opcode <= 2)
      {
        if (opcode != 0)
        {
          partialOpcode_ = opcode;
          partial_.clear();
        }
        partial_ += data;
        if (partial_.size() > MAX_MESSAGE)
          close();
        else if (last)
        {
          message.swap(partial_);
          partial_.clear();
          return partialOpcode_ == 1 ? Got::Text : Got::Binary;
        }
      }
      continue;
    }
    if (socket_ < 0)
      break;
    if (waited)
      return Got::Nothing;
    pollfd ready{socket_, POLLIN, 0};
    if (poll(&ready, 1, waitMs) <= 0)
      return Got::Nothing;
    char part[16384];
    const ssize_t n = recv(socket_, part, sizeof(part), 0);
    if (n <= 0)
      close();
    else
      in_.append(part, (size_t)n);
    waited = true;
  }
  return Got::Closed;
}

void WebSocket::close()
{
  if (socket_ >= 0)
    ::close(socket_);
  socket_ = -1;
  in_.clear();
  partial_.clear();
}
