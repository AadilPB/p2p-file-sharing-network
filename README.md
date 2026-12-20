# Peer-to-peer File Sharing Network
A peer-to-peer file sharing system in C, with a UDP index server and TCP peer-to-peer transfers. 

## Requirements
A POSIX environment with GCC and make, which can be any of the following: Linux, macOS, WSL, or MSYS2 (must be the MSYS shell).

## Build 

On your host PC for the index server, input the following into a command line:
```bash
make index
```

On any host computer or terminal that will act as a peer, input the following:
```bash
make peer
```

## Run

**1. Start the index server** 
On any host computer or terminal that will act as the index server, enter the following command in a POSIX terminal:
```bash
./index <port>
```
The port number can be any port from 15000 to 65535 and if the port number is omitted, it defaults to 15000. 

**2. Start one or more peers**
On any host computer or terminal that will act as a peer, enter the following command in a POSIX terminal:
```bash
./peer <server_ip> <port>
```
The server_ip is the IP address of the index server, while port is the port number of the index server. To test on a single machine, use `127.0.0.1` as the server IP and run each peer from its own folder. 

**3. Using the Peer**
When prompted, enter a peer name (max 9 characters) and then make use of any of the following commands:
| Command    | Action                                          |
|------------|-------------------------------------------------|
| `O`        | List content registered on the server           |
| `R <file>` | Register a file from the current folder         |
| `D <file>` | Download a file, then auto-register it          |
| `T <file>` | Deregister a file                               |
| `N <name>` | Change your peer name                           |
| `Q`        | Quit (deregisters all your files)               |



