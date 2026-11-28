extern "C" {
#include "../../http_server_header.h"   
}

#include <gtest/gtest.h>
#include <cstring>
#include <regex.h>
#include <unistd.h>
#include <sys/socket.h>

class HTTPRecvTest : public testing::Test {
protected:
    int sockets[2];

    void SetUp() override {
        ASSERT_EQ(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets), 0);
    }

    void TearDown() override {
        if(sockets[0] != -1) {
            close(sockets[0]);
        }
        if(sockets[1] != -1) {
            close(sockets[1]);
        }
    }

    void send_request(char* buffer) {
        shutdown(sockets[1], SHUT_WR);

        ASSERT_EQ(send(sockets[0], buffer, strlen(buffer), 0), strlen(buffer));
    }

};


TEST_F(HTTPRecvTest, RecvNoLen) {
    
}