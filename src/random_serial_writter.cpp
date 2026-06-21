#include <chrono>
#include <cstdint>
#include <format>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

/// \todo Instead of sending strings let send a data structure to represent laser data

struct LaserData
{
  float intensity;
  std::uint64_t timestamp;
};

int
main(int argc, char** argv)
{
  if (argc < 2) {
    std::cerr << "Error - Usage: exe serial-device" << std::endl;
    return EXIT_FAILURE;
  }

  const char* serial_device = argv[1];
  std::cout << "Writing to serial device: " << serial_device << std::endl;

  std::vector<std::string> possibleStrings{
    "string1",
    "string2",
    "string3",
    "string4",
    "string5",
  };

  std::ofstream tty(serial_device, std::ios::out | std::ios::binary);
  if (!tty.is_open()) {
    std::cerr << "Failed to open serial device: " << serial_device << std::endl;
    return EXIT_FAILURE;
  }

  std::size_t counter = 0;
  while (true) {
    const auto& str = possibleStrings[counter];
    tty.write(str.data(), static_cast<std::streamsize>(str.size()));
    tty.put('\n');
    tty.flush();

    std::cout << std::format("Printed str '{}' in serial port\n", str);

    counter = (counter + 1) % possibleStrings.size();
    std::this_thread::sleep_for(100ms);
  }

  return EXIT_SUCCESS;
}