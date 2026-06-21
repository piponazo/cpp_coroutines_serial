# cpp_coroutines_serial

A small CMake + C++20 project that demonstrates using coroutines to read from and write to a serial device.

## Build

```bash
cmake -S . -B build
cmake --build build
```

## Run

The executable expects a serial device path as an optional argument. If you do not provide one, it defaults to `/tmp/coroutine-serial-demo`.

```bash
./build/src/cpp_coroutines_serial /dev/tty.usbserial
```

## Notes

- This is a toy project that I'm creating to learn how to use coroutines for interacting with devices connected via serial port.
- We can fake the serial endpoint with tools like `socat`.
- The code uses a small `Task<T>` coroutine wrapper and simple poll-based waiting for readable/writable file descriptors.

## About pseudo-terminals (PTY)

A PTY pair behaves like:

```
your app <--> /dev/pts/X  <====>  /dev/pts/Y <--> mock device
```

To create this setup one can use `socat`:

```sh
socat -d -d pty,raw,echo=0 pty,raw,echo=0
2026/06/20 10:42:29 socat[51139] N PTY is /dev/ttys003
2026/06/20 10:42:29 socat[51139] N PTY is /dev/ttys004
2026/06/20 10:42:29 socat[51139] N starting data transfer loop with FDs [5,5] and [7,7]
```

Note that when you run this program in the terminal, it will block it. You can always use `&` to
detach. From the previous output it is important to take note on the first 2 lines which indicates
the new pseudo terminals created for you:

```
PTY is /dev/ttys003
PTY is /dev/ttys004
```

From here:
- The coroutines code should open `/dev/ttys003`
- The mock program will write to `/dev/ttys004`

Features:
- bidirectional
- behaves like a real serial device
- works with poll, read, write
- zero coding required for setup