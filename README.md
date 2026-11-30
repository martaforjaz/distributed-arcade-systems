# Distributed Arcade Systems Coursework

I built this group project with João Pedro Fonseca for Systems Programming at Instituto Superior Técnico. Our goal was to coordinate a C server and terminal clients with ZeroMQ, then broadcast state and scores. I verified that all four components build on Linux and that a client can connect, receive a player ID, and disconnect.

## Project

We used request/reply messages for player commands, publish/subscribe for game state, and Protocol Buffers for score updates. I included the architecture and runnable Linux build so the message flow can be followed from the terminal.

## Terminal demo

![Terminal output showing the server starting and the client connecting, receiving a player ID, and disconnecting](figures/terminal-demo.gif)

I rendered the animation from the [actual Linux job output](https://github.com/martaforjaz/distributed-arcade-systems/actions/runs/46331808160). The [transcript](figures/terminal-demo.txt) shows the connection flow one client at a time.

I removed per-player heap allocations from score serialization and pack the protobuf directly into a ZeroMQ message. The [Linux build and connection checks](https://github.com/martaforjaz/distributed-arcade-systems/actions/runs/46333955702) passed after the change.

![ZeroMQ request, state, and score message flow](figures/architecture.svg)

[Vector figure](figures/architecture.pdf)

## Reproduce

On Linux, install GCC, Make, ZeroMQ, ncurses, pthreads, and protobuf-c. On Debian or Ubuntu the library packages are `libzmq3-dev`, `libncurses-dev`, and `libprotobuf-c-dev`.

```sh
make
./game-server/game-server
# In a second terminal:
./astronaut-client/astronaut-client
```

The other terminal views are `./outer-space-display/outer-space-display` and `./astronaut-display-client/astronaut-display-client`. Run on an isolated local network. The top-level build enables optimization and compiles all four components. The [Linux workflow](https://github.com/martaforjaz/distributed-arcade-systems/actions/workflows/build.yml) validates the build and exercises client connection and disconnect in a pseudo-terminal.

![Example client connection and Linux workflow checks](figures/example-and-metrics.svg)

[Verification counts](figures/verification.json) and [vector PDF](figures/example-and-metrics.pdf). Counts reflect the Linux workflow, with figures styled after [figures4papers](https://github.com/ChenLiu-1996/figures4papers).
