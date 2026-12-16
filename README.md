# http_server
Repository for http server

### Dependecies

* POSIX-Compliant OS
* CMake
* GNU Make
* GCC Compiler for C
* regex library for C
* sqlite C connector and sqlite for manual db setup or modifications
* googletest library for running tests

### Installation

* To clone the repository enter
```
git clone git@github.com:TheScorn/http_server.git
```
* After successful clone use cmake command to prepare Makefile for compilation inside build directory
```
cmake -B {Project build dir} -S {Project source dir}
```
* Compile build with Make whilst beeing in {Project build dir}
```
make
```

### Executing program

Main file after compilation is "http_server.out"
To run the program enter 
```
{path to http_server.out}
```

To access more information about flags enter
```
{path to http_server.out} -h
```

### Next on the list

* New way of handling responses after parsing
* Actually Handling Connection: keep-alive
* Thread pool
* Compression
* Add required args to login
* Add recieving body to login
* Add parsing login body