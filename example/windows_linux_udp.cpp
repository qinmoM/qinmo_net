#include <qinmo/net.h>

int main()
{
    using namespace qinmo;
    using namespace qinmo::net;

    InetAddr local;
    local.setIP("127.0.0.1");
    local.setPort(7128);

    InetAddr peer;
    peer.setIP("192.168.167.90");
    peer.setPort(7129);

    /// blocking
    SocketUDP sock = SocketUDP::createRaw(local);
    if (sock.isValid())
        std::cout << "OK" << std::endl;

    std::cout << sock.sendto("hello", 6, peer) << std::endl;

    /// non-blocking
    // SocketTCP sock2 = SocketTCP::createNonBlockOrDie(local);
    // if (sock2.isValid())
    //     std::cout << "OK" << std::endl;

    // char buf[256];
    // int l = sock2.recv(buf, sizeof(buf));
    // if (-1 == l)
    // {
    //     switch (getLastError())
    //     {
    //         case SocketError::Interrupted: /* linux */ break;
    //         case SocketError::WouldBlock: break;
    //         case SocketError::Other: /* perform */ break;
    //     }
    // }

    return 0;
}