#include <cerrno>
#include <chrono>
#include <coroutine>
#include <cstring>
#include <exception>
#include <fcntl.h>
#include <iostream>
#include <optional>
#include <poll.h>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/types.h>
#include <unistd.h>

using namespace std::chrono_literals;

template<typename T>
class Task
{
public:
  struct promise_type
  {
    std::optional<T> value;
    std::exception_ptr error;

    Task get_return_object()
    {
      return Task{std::coroutine_handle<promise_type>::from_promise(*this)};
    }

    std::suspend_always initial_suspend() const noexcept { return {}; }
    std::suspend_always final_suspend() const noexcept { return {}; }

    void return_value(T v) { value = std::move(v); }

    void unhandled_exception() { error = std::current_exception(); }
  };

  using handle_type = std::coroutine_handle<promise_type>;

  explicit Task(handle_type handle)
    : handle_(handle)
  {
  }
  Task(const Task&) = delete;
  Task& operator=(const Task&) = delete;

  Task(Task&& other) noexcept
    : handle_(std::exchange(other.handle_, {}))
  {
  }
  Task& operator=(Task&& other) noexcept
  {
    if (this != &other) {
      if (handle_) {
        handle_.destroy();
      }
      handle_ = std::exchange(other.handle_, {});
    }
    return *this;
  }

  ~Task()
  {
    if (handle_) {
      handle_.destroy();
    }
  }

  T get()
  {
    if (!handle_) {
      throw std::runtime_error("task has already been moved");
    }

    while (!handle_.done()) {
      handle_.resume();
    }

    if (handle_.promise().error) {
      std::rethrow_exception(handle_.promise().error);
    }

    if (!handle_.promise().value) {
      throw std::runtime_error("task completed without a result");
    }

    T result = std::move(*handle_.promise().value);
    handle_.destroy();
    handle_ = {};
    return result;
  }

private:
  handle_type handle_;
};

struct WaitReadable
{
  int fd;

  bool await_ready() const noexcept { return false; }

  bool await_suspend(std::coroutine_handle<>) const noexcept
  {
    pollfd descriptor{};
    descriptor.fd = fd;
    descriptor.events = POLLIN;

    while (::poll(&descriptor, 1, 1000) < 0 && errno == EINTR) {
    }

    return false;
  }

  void await_resume() const noexcept {}
};

struct WaitWritable
{
  int fd;

  bool await_ready() const noexcept { return false; }

  bool await_suspend(std::coroutine_handle<>) const noexcept
  {
    pollfd descriptor{};
    descriptor.fd = fd;
    descriptor.events = POLLOUT;

    while (::poll(&descriptor, 1, 1000) < 0 && errno == EINTR) {
    }

    return false;
  }

  void await_resume() const noexcept {}
};

class SerialPort
{
public:
  explicit SerialPort(std::string path)
    : path_(std::move(path))
  {
  }

  bool open()
  {
    fd_ = ::open(path_.c_str(), O_RDWR | O_NOCTTY | O_NDELAY);
    if (fd_ < 0) {
      std::cerr << "Unable to open serial device '" << path_ << "': " << std::strerror(errno)
                << '\n';
      return false;
    }
    return true;
  }

  void close()
  {
    if (fd_ >= 0) {
      ::close(fd_);
      fd_ = -1;
    }
  }

  Task<std::string> read_until(char delimiter)
  {
    if (fd_ < 0) {
      throw std::runtime_error("serial port is not open");
    }

    std::string buffer;

    while (true) {
      char byte = '\0';
      ssize_t bytes_read = ::read(fd_, &byte, 1);

      if (bytes_read == 1) {
        buffer.push_back(byte);
        if (byte == delimiter) {
          co_return buffer;
        }
        continue;
      }

      if (bytes_read == 0) {
        co_return buffer;
      }

      if (errno == EINTR) {
        continue;
      }

      if (errno == EAGAIN || errno == EWOULDBLOCK) {
        co_await WaitReadable{fd_};
        continue;
      }

      throw std::runtime_error("read failed on " + path_ + ": " + std::strerror(errno));
    }
  }

  Task<std::size_t> write(std::string_view payload)
  {
    if (fd_ < 0) {
      throw std::runtime_error("serial port is not open");
    }

    std::size_t sent = 0;

    while (sent < payload.size()) {
      ssize_t written = ::write(fd_, payload.data() + sent, payload.size() - sent);

      if (written > 0) {
        sent += static_cast<std::size_t>(written);
        continue;
      }

      if (written == 0) {
        continue;
      }

      if (errno == EINTR) {
        continue;
      }

      if (errno == EAGAIN || errno == EWOULDBLOCK) {
        co_await WaitWritable{fd_};
        continue;
      }

      throw std::runtime_error("write failed on " + path_ + ": " + std::strerror(errno));
    }

    co_return sent;
  }

private:
  std::string path_;
  int fd_ = -1;
};

int
main(int argc, char** argv)
{
  std::string device = argc > 1 ? argv[1] : "/tmp/coroutine-serial-demo";

  SerialPort port(device);
  if (!port.open()) {
    return 1;
  }

  std::cout << "Opened serial device: " << device << '\n';

  try {
    const std::string payload = "hello from coroutines\n";
    std::cout << "Sending payload (" << payload.size() << " bytes)...\n";
    std::size_t written = port.write(payload).get();
    std::cout << "Wrote " << written << " bytes\n";

    std::cout << "Waiting for a line of input...\n";
    std::string line = port.read_until('\n').get();
    std::cout << "Received: " << line;
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << '\n';
    port.close();
    return 1;
  }

  port.close();
  return 0;
}
