#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include <netinet/in.h>
#include <regex.h>

#ifndef HTTP_SERVER_H
#define HTTP_SERVER_H

#define HTTP_SERVER_VERSION_MAJOR 1
#define HTTP_SERVER_VERISON_MINOR 11
#define DB_PATH "/home/thescorn/science/mine/home_server/http_server/Database/http_server.db"

#define VERBOSE_INIT_DEFAULT false
#define VERBOSE_INPUT_DEFAULT false
#define DEFAULT_PORT 54001
#define PAGES "./pages"
//zmieniamy bufor wejściowy na 100kB, to i tak jest aż nadto
#define DEFAULT_BUFFER_SIZE 102400
#define DB_HOST "localhost"
#define DB_USER "http_server"
#define DB_PASSWORD "passwd"
#define DB "HTTP_SERVER_INFO"
#define DEFAULT_SESSION_ID_LENGTH 24
#define DEFAULT_SESSION_ID_LIFESPAN 30
#define MAX_NUMBER_OF_PAGE_VAR 10
#define DEFAULT_NAS_IP "127.0.0.1"
#define DEFAULT_NAS_PORT 54004
#define DEFAULT_URI_MAX_LEN 128
#define DEFAULT_FROM_EMAIL_LEN 80
#define DEFUALT_CONTENT_TYPE_LEN 50
#define DEFAULT_COOKIE_LEN 128
#define DEFAULT_HOST_LEN 128
/////////////////////////////////////////////////////////////////////////
//external handle

struct request_struct2 {
    int client_fd;
    char* buffer;
    regmatch_t matches[4];
    int session_id_length;
    struct sockaddr_in* NAS_add;
    char* db_path;
};

typedef int (*route_callback)(struct request_struct2*);

typedef struct {
    const char* regex;
    route_callback callback;
} callback_entry;

int http_NAS_routine(struct request_struct2* request);

extern callback_entry external_callbacks[];

int handle_external(int client_fd, char* buffer, int session_id_length, struct sockaddr_in* NAS_add, char* db_path);

/////////////////////////////////////////////////////////////////////////

enum http_method_en {
    GET, POST, HEAD, PUT, DELETE, CONNECT, OPTIONS, TRACE
};

enum http_version_en {
    HTTP10, HTTP11, HTTP2, HTTP3
};



struct input_args_struct {
    bool verbose_init;
    bool print_help;
    uint16_t selected_port;
    int uri_max_len;
    int session_id_length;
    int session_id_lifespan;
    struct sockaddr_in NAS_add;
};

struct handle_args_struct {
    bool verbose_init;
    bool test_passed;
    int client_fd;
    int session_id_length;
    int session_id_lifespan;
    int uri_max_len;
    struct sockaddr_in NAS_add;
};

struct file_info_struct {
    char file_path[100];
    int zone_id;
    char zone_name[30];
    int zone_type;
};

struct client_info_struct {
    bool logged_in;
    int elevated;
    char name[30];
    char email[40];
    char password[30];
    char NAS_username[30];
    char NAS_password[30];
    
};

enum connection_type_en {
    UNKNOWN_con, GET_con, LOGIN_con, LOGOUT_con, NAS_con
};

void *handle_client(void *arg);

bool case_insensitive_compare(const char *word1, const char *word2);

char *get_file_case_insensitive(const char *file_name);

int build_http_response(const char *file_path, const char *file_ext, char **response);





int handle_arguments(int argc, char **argv,struct input_args_struct *args);

int get_file_info(char* db_path, char *filename, struct file_info_struct* page_info);

int get_client_info(char* name, char* password, struct client_info_struct* client_info);

int test_con();

int test_NAS_connection(struct sockaddr_in* NAS_add);

//////////////////////////////////////////////////////////////////////////
//Functions included in Tests are inside this bracket

#ifdef __cplusplus
extern "C" {
#endif

struct request_struct {
    bool connection_keep_alive;
    bool expect_continue;
    char multipart_flags;
    enum http_method_en http_method;
    char uri_path[DEFAULT_URI_MAX_LEN];
    char from_email[DEFAULT_FROM_EMAIL_LEN];
    char content_type[DEFUALT_CONTENT_TYPE_LEN];
    char cookie[DEFAULT_COOKIE_LEN];
    char host[DEFAULT_HOST_LEN];
    char boundary[71]; //maksymalna długość zakładana w normach
    enum http_version_en http_version;
    size_t content_length;
    char* session_id;
    char* message_body;
};

//////////////////////////////////////////////////////////////////////
//Simple functionalities

int generate_session_id(int length, char* token);

const char *get_file_extension(const char *filename);

char * get_username(char * authorization);

char * get_password(char * authorization);

char *url_decode(const char *src);

unsigned char * base64_decode(const unsigned char *src, size_t len, size_t *out_len);

const char *get_mime_type(const char *file_ext);

int load_file(char* file_path, char** file);

int add_response_header(char* raw, const char* file_ext, char** processed);

//////////////////////////////////////////////////////////////////////////
//http_functions
int http_recv(int client_fd, char **buffer, int buffer_size);

int send_routine(int client_fd, char* message);

int http_current_time(char* date);

int send_http_200_OK(int client_fd, char* message);

int send_http_200_OK_set_cookie(int client_fd, char* session_id, int session_id_lifespan);

int send_http_201_Created(int client_fd, char* message);

int send_http_302_Found_main(int client_fd, bool clear_cookie);

int send_http_302_Found_login(int client_fd, bool clear_cookie);

int send_http_400_Bad_Request(int client_fd, char* error);

int send_http_401_Unauthorized(int client_fd);

int send_http_403_Forbidden(int client_fd, char* error);

int send_http_404_Not_Found(int client_fd);

int send_http_414_Request_URI_Too_Long(int client_fd, int uri_max_len);

int send_http_500_Internal_Server_Error(int client_fd, char* error);

int send_http_501_Not_Implemented(int client_fd, char* error);

int send_http_502_Bad_Gateway(int client_fd);

int send_http_503_Service_Unavailable(int client_fd, char* error);

int send_http_505_HTTP_Version_Not_Supported(int client_fd);

//////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////
//http request handlers

int http_get_routine(int client_fd, char* buffer, char* uri, char* db_path);

int http_logout_routine(int client_fd, char* buffer, char* db_path);

int http_login_routine(int client_fd, char* buffer, int session_id_length, int session_id_lifespan, char* db_path);

int http_recv_parse(int client_fd, char** buffer, struct request_struct* request, int buffer_size, int uri_max_len, size_t* body_bytes_recvd, char** headers_end);
/////////////////////////////////////////////////

#ifdef __cplusplus
}
#endif

////////////////////////////////////////////////////////////////////////


int authenticate(char* db_path, char* login, char* password, int* user_id);

int save_session_id(char* db_path, char* session_id, int user_id, time_t expiry);

int authorize(char* db_path, char* session_id, struct client_info_struct* client_info);

int authorize_NAS(char* db_path, char* session_id, struct client_info_struct* client_info);

int drop_all_sessions(char* db_path);

int drop_session(char* db_path, char* sesion_id);

int last_occurence(char* str, char chr);



#endif
