#pragma once
#include <string>

/** A server address such as "http://127.0.0.1:3000". */
struct Address
{
  std::string host;
  std::string port;
};
bool readAddress(const std::string &url, Address &address);

/** Sends JSON and returns the HTTP status, or 0 if the server cannot be reached. */
int httpPost(const Address &address, const std::string &path, const std::string &json, std::string &answer);

/** A small WebSocket client, enough for a server on this computer or in the home network. No encryption. */
class WebSocket
{
public:
  ~WebSocket() { close(); }
  bool open(const Address &address, const std::string &path);
  bool sendText(const std::string &text) { return send(1, text.data(), text.size()); }
  bool sendBinary(const void *data, size_t length) { return send(2, data, length); }

  enum class Got
  {
    Nothing, // within the time
    Text,
    Binary,
    Closed,
  };
  Got receive(std::string &message, int waitMs);
  void close();

private:
  bool send(int opcode, const void *data, size_t length);
  bool frame(int &opcode, bool &last, std::string &data);

  int socket_ = -1;
  std::string in_;      // received, not used yet
  std::string partial_; // a message that comes in several frames
  int partialOpcode_ = 0;
};
