# Peer-to-peer File Sharing Network
A peer-to-peer file sharing system in C, with a UDP index server and TCP peer-to-peer transfers using content servers. 

## Build 
To build this project, you will need GCC and make. 

On your host PC for the index server, input the following into a command line:
```bash
make index
```

On any host computer or terminal that will act as a peer, input the following:
```bash
make peer
```

Then, in a POSIX terminal on the host PC that will hold 
