# Manual test plan

1. Build with the README command and run `chat.exe server 5050`.
2. Start two client terminals. Confirm both receive the welcome line and join notice.
3. Send a line from client A; confirm client B receives `[GuestN] message`.
4. Rename client A with `/name Alice`; send another line and confirm the new name is broadcast.
5. Exit client A with `/quit`; client B should receive a leave notice and remain connected.
6. Try connecting to a closed port; the client should print a connection error and exit.

The app is plaintext and should only be used on localhost or a trusted LAN.
