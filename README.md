# MiniRedisClient

A load client for MiniRedis, written in C++.

## Now

One TCP connection to `127.0.0.1:60000`. It sends `GET`, `SET`, `INC`, and `DEL` for `Car`, `Ship`, `Airplane`, and `Bicycle`.

Each iteration is one command, several commands in one `send`, or several commands split across two `send` calls. A split is never on a `\n`. After sending, it reads until one reply line has arrived per command. Nagle is disabled on the socket.

## Build

```sh
cmake -B build
cmake --build build
./build/MiniRedisClient
```

Requires CMake 4.4 and C++26. Start MiniRedis before the client.

## Clang Tidy

```sh
clang-tidy \
  main.cpp \
  -checks='-*,
    bugprone-*,
    clang-analyzer-*,
    concurrency-*,
    cppcoreguidelines-*,
    performance-*,
    portability-*,
    readability-*,
    modernize-*,
    misc-include-cleaner,
    -portability-avoid-pragma-once,
    -modernize-use-trailing-return-type,
    -readability-braces-around-statements,
    -readability-function-cognitive-complexity,
    -readability-identifier-length' \
  -warnings-as-errors='*' \
  -header-filter='.*' \
  -- \
  -std=c++26 \
  -DLOGS
```
