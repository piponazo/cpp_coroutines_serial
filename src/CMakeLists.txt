add_executable(cpp_coroutines_serial main.cpp)
add_executable(random_serial_writter random_serial_writter.cpp)

target_compile_features(cpp_coroutines_serial PRIVATE cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(cpp_coroutines_serial PRIVATE -Wall -Wextra -Wpedantic)
endif()
