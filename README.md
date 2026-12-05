# COMP1027 Group Coursework 

Title: Socket Programming

# Build

**The requirements restrict usage to Windows.**

```
gcc src/FirstClient.c -o FirstClient.exe -static -lws2_32
gcc src/SecondClient.c -o SecondClient.exe -static -lws2_32
gcc src/Server.c -o Server.exe -static -lws2_32
```

# Usage

```
./Server.exe
./FirstClient.exe
./SecondClient.exe
```
