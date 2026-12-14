extern "C" {
#include "../../http_server_header.h"
}

#include <gtest/gtest.h>
#include <cstring>
#include <regex.h>
#include <unistd.h>
#include <sys/socket.h>

class HTTPRecvParseTest : public testing::Test {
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
        //shutdown(sockets[1], SHUT_WR);

        ASSERT_EQ(send(sockets[0], buffer, strlen(buffer), 0), strlen(buffer));
    }

};

TEST_F(HTTPRecvParseTest, GET10) {
    char* buffer = (char*)malloc(10400);
    char req[] = "GET /main_page.html HTTP/1.0\r\nHost: 127.0.0.1\r\n\r\n";
    struct request_struct request;
    size_t body_bytes_recvd;
    send_request(req);
    char status = http_recv_parse(sockets[1], &buffer, &request, 10400, 512, &body_bytes_recvd);
    ASSERT_EQ(status, 0);
    ASSERT_EQ(request.http_method, 0);
    ASSERT_EQ(request.http_version, 0);
    EXPECT_STREQ(request.uri_path, "/main_page.html");
    EXPECT_EQ(body_bytes_recvd, 0);
    free(buffer);
}

TEST_F(HTTPRecvParseTest, GET11) {
    char req[] = "GET /main_page.html HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n";
    struct request_struct request;
    size_t body_bytes_recvd;
    char* buffer = (char*)malloc(10400);
    send_request(req);
    char status = http_recv_parse(sockets[1], &buffer, &request, 10400, 512, &body_bytes_recvd);
    ASSERT_EQ(status, 0);
    ASSERT_EQ(request.http_method, 0);
    ASSERT_EQ(request.http_version, 1);
    EXPECT_STREQ(request.uri_path, "/main_page.html");
    EXPECT_EQ(body_bytes_recvd, 0);
    free(buffer);
}


TEST_F(HTTPRecvParseTest, BodyWithHeader) {
    char req[] = "GET /main_page.html HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Length: 6\r\n\r\n123456";
    struct request_struct request;
    size_t body_bytes_recvd;
    char* buffer = (char*)malloc(10400);
    send_request(req);
    char status = http_recv_parse(sockets[1], &buffer, &request, 10400, 512, &body_bytes_recvd);
    ASSERT_EQ(status, 0);
    ASSERT_EQ(request.http_method, 0);
    ASSERT_EQ(request.http_version, 1);
    EXPECT_STREQ(request.uri_path, "/main_page.html");
    EXPECT_EQ(request.content_length, 6);
    free(buffer);
}

TEST_F(HTTPRecvParseTest, DubleHost) {
    char req[] = "GET /main_page.html HTTP/1.1\r\nHost: 127.0.0.1\r\nDate: Tue, 29 Oct 2024 16:56:32 GMT\r\nHost: 127.0.0.1\r\n\r\n";
    struct request_struct request;
    size_t body_bytes_recvd;
    char* buffer = (char*)malloc(10400);
    send_request(req);
    char status = http_recv_parse(sockets[1], &buffer, &request, 10400, 512, &body_bytes_recvd);
    ASSERT_EQ(status, -6);
    free(buffer);
}

TEST_F(HTTPRecvParseTest, UnknownMethod) {
    char req[] = "Some /main_page.html HTTP/1.1\r\nHost: 127.0.0.1\r\nDate: Tue, 29 Oct 2024 16:56:32 GMT\r\nHost: 127.0.0.1\r\n\r\n";
    struct request_struct request;
    size_t body_bytes_recvd;
    char* buffer = (char*)malloc(10400);
    send_request(req);
    char status = http_recv_parse(sockets[1], &buffer, &request, 10400, 512, &body_bytes_recvd);
    ASSERT_EQ(status, -2);
    free(buffer);
}

TEST_F(HTTPRecvParseTest, TooLongUri) {
    char req[] = "GET /mmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmmfjdmfjdsjnfjsdnfsjmdjfmsjdfnsjdnfjsndfjsmdjfnsdjfnsjdfsmdjfsjdfsmdjfmskdmfsjndfjsndjfnsdmfksmdjfnsjdnfjsmdkfmsjdnfsjndjfsmjdnmfjsndjfsnnjdfmsdnmjfnsjdnfjsndffsindiannnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnfenfusnfnsjdnfjsndufnsidnfsidjnfisjdnfisjdnfisjndfjsnijfnisjdnfijenfiwjenifwjenifwjenfiwjenfiwjenfiwjnefijsndijfnsijdnijnwijenfwijenfiwjdnfiwjndf HTTP/1.1\r\n\r\n";
    struct request_struct request;
    size_t body_bytes_recvd;
    char* buffer = (char*)malloc(10400);
    send_request(req);
    char status = http_recv_parse(sockets[1], &buffer, &request, 10400, 512, &body_bytes_recvd);
    ASSERT_EQ(status, -4);
    free(buffer);
}

TEST_F(HTTPRecvParseTest, UnknownVersion) {
    char req[] = "GET /main_page.html HTTP/8\r\nHost: 127.0.0.1\r\n\r\n";
    struct request_struct request;
    size_t body_bytes_recvd;
    char* buffer = (char*)malloc(10400);
    send_request(req);
    char status = http_recv_parse(sockets[1], &buffer, &request, 10400, 512, &body_bytes_recvd);
    ASSERT_EQ(status, -5);
    free(buffer);
}

TEST_F(HTTPRecvParseTest, FromHeader) {
    char req[] = "GET /main_page.html HTTP/1.1\r\nHost: 127.0.0.1\r\nFrom: example.mail@gmail.com\r\n\r\n";
    struct request_struct request;
    size_t body_bytes_recvd;
    char* buffer = (char*)malloc(10400);
    send_request(req);
    char status = http_recv_parse(sockets[1], &buffer, &request, 10400, 512, &body_bytes_recvd);
    ASSERT_EQ(status, 0);
    ASSERT_EQ(request.http_method, 0);
    ASSERT_EQ(request.http_version, 1);
    EXPECT_STREQ(request.uri_path, "/main_page.html");
    EXPECT_STREQ(request.from_email, "example.mail@gmail.com");
    EXPECT_EQ(request.expect_continue, false);
    free(buffer);
}

TEST_F(HTTPRecvParseTest, 100Continue) {
    char req[] = "GET /main_page.html HTTP/1.1\r\nHost: 127.0.0.1\r\nExpect: 100-continue\r\n\r\n";
    struct request_struct request;
    size_t body_bytes_recvd;
    char* buffer = (char*)malloc(10400);
    send_request(req);
    char status = http_recv_parse(sockets[1], &buffer, &request, 10400, 512, &body_bytes_recvd);
    ASSERT_EQ(status, 0);
    ASSERT_EQ(request.http_method, 0);
    ASSERT_EQ(request.http_version, 1);
    EXPECT_STREQ(request.uri_path, "/main_page.html");
    EXPECT_EQ(request.expect_continue, true);
    free(buffer);
}

TEST_F(HTTPRecvParseTest, KeepAlive) {
    char req[] = "GET /main_page.html HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: keep-alive\r\n\r\n";
    struct request_struct request;
    size_t body_bytes_recvd;
    char* buffer = (char*)malloc(10400);
    send_request(req);
    char status = http_recv_parse(sockets[1], &buffer, &request, 10400, 512, &body_bytes_recvd);
    ASSERT_EQ(status, 0);
    ASSERT_EQ(request.http_method, 0);
    ASSERT_EQ(request.http_version, 1);
    EXPECT_STREQ(request.uri_path, "/main_page.html");
    EXPECT_EQ(request.expect_continue, false);
    EXPECT_EQ(request.connection_keep_alive, true);
    free(buffer);
}

TEST_F(HTTPRecvParseTest, UnknownHeader) {
    char req[] = "GET /main_page.html HTTP/1.1\r\nWeirdHeader: something\r\nHost: 127.0.0.1\r\n\r\n";
    struct request_struct request;
    size_t body_bytes_recvd;
    char* buffer = (char*)malloc(10400);
    send_request(req);
    char status = http_recv_parse(sockets[1], &buffer, &request, 10400, 512, &body_bytes_recvd);
    ASSERT_EQ(status, -6);
    free(buffer);
}
