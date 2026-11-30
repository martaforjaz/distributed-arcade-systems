# Distributed Arcade Systems Coursework

A multiplayer terminal application must coordinate concurrent commands and keep remote displays consistent.

## Project

The Systems Programming submission demonstrates a C server, terminal clients, ZeroMQ messaging, and a Protocol Buffers score component. This archive documents the submitted networking and concurrency work.

## Reproduce

On Linux, install GCC, Make, ZeroMQ, ncurses, pthreads, and protobuf-c. On Debian or Ubuntu the library packages are `libzmq3-dev`, `libncurses-dev`, and `libprotobuf-c-dev`.

```sh
make
./game-server/game-server
# In a second terminal:
./astronaut-client/astronaut-client
```

The other terminal views are `./outer-space-display/outer-space-display` and `./astronaut-display-client/astronaut-display-client`. Run on an isolated local network. The top-level build enables optimization and compiles all four components. The Linux workflow validates the build and exercises client connection and disconnect in a pseudo-terminal.
