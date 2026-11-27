# qinmo_net

- This is my net library. Implementation based on C++11 and Reactor model.
- Reference [muduo](https://github.com/chenshuo/muduo).

## Tutorials

Simple example1(Linux-Only):

```cpp
#include <qinmo/net.h>

int main()
{
    qinmo::net::EventLoop loop;

    qinmo::net::InetAddr addr;
    // addr.setIP(...);
    // addr.setPort(...);
    qinmo::net::TcpServer server(&loop, addr, 0);
    // server.setConnectFunc(...);
    // server.setDisconnectFunc(...);

    server.start();
    loop.loop();

    return 0;
}
```

Simple example2(Linux and Windows):

```cpp
#include <qinmo/net.h>

int main()
{
    qinmo::net::InetAddr local;
    // local.setIP(...);
    // local.setPort(...);
    qinmo::net::InetAddr peer;
    // peer.setIP(...);
    // peer.setPort(...);

    SocketUDP sock = SocketUDP::createRaw(local);
    if (!sock.isValid())
        std::exit(-1);

    std::cout << "send bytes:" << sock.sendto("hello", 6, peer) << std::endl;
}
```

[See details](./example/).

## Install

After obtaining the code, go back to your project root directory and run CMakeLists.txt script:

```shell
mkdir build && cd build
cmake ..
make
```

### How to get the code

If your project structure as follows:

```cpp
project/
├── external/       # third-party
├── include/
├── src/
└── CMakeLists.txt
```

────If you want to compile this library, views follow the steps:

- You can `cd` into `external/` folder and run following command to clone this repository.
- Or you can use `git module`.

```shell
# method 1:
# `cd` in folder for third-party
git clone -b main --single-branch --recurse-submodules https://github.com/qinmoM/qinmo_net

# method 2:
git init
git submodule add https://github.com/qinmoM/qinmo_net external/qinmo_net
git submodule update --init --recursive
```

- Then add the following lines to the end of your *CMakeLists.txt*:

```cmake
add_subdirectory(external/qinmo_net)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        qinmo_net
)

# Logs in qinmo_net need to be specified manually if you want to display them.
# target_compile_definitions(qinmo_net
#     PRIVATE
#         # QINMO_LOG_LEVEL=0
#         # QINMO_LOG_OUTPUT_MODEL=1
# )
```

---  
> Raws socket are cross-platform, but TcpServer-related supports linux-only.  
> Welcome to discuss.
