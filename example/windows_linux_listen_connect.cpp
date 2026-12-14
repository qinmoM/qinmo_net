#include <qinmo/net.h>

int main()
{
    using namespace qinmo::net;
    InetAddr local;
    // local.setIP(...);
    // local.setPort(...);

    InetAddr peer;
    // peer.setIP(...);
    // peer.setPort(...);

    TcpListen l{TcpListen::createRaw(local)};
    l.bind(local);
    l.listen();
    while (true)
    {
        InetAddr cliAddr;
        TcpConnect cli = l.accept(cliAddr);

        qinmo::println(cliAddr.getIP(), " : ", cliAddr.getPort());

        // cli.send(...);
        // cli.shutdownWrite();
    }

    return 0;
}