# Threaded C++ Chat

A small multi-client TCP chat app built with C++17, sockets, and one worker thread per connected client. The server broadcasts messages to all connected clients and handles disconnects cleanly. It is intended for localhost/LAN learning, not internet exposure or encrypted communication.

## Build and run
Windows (MSVC Developer Command Prompt): `cl /std:c++17 /EHsc /W4 chat.cpp ws2_32.lib`

Run `chat.exe server 5050`, then in other terminals run `chat.exe client 127.0.0.1 5050`. Enter `/quit` to leave. The host firewall may prompt if using a LAN address.

Run the two-client integration checks with `powershell -NoProfile -ExecutionPolicy Bypass -File .\test-chat.ps1`. The checks cover connection welcomes, join notices, message broadcasts, renaming, and disconnect notices.

## Sample output
```text
[server] listening on port 5050
[server] client 1 joined
[Alice] hello everyone
```

This demo sends plaintext. Do not send credentials or sensitive messages.
