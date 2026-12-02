#include "http_server_header.h"
#include "external_http_NAS.h"
#include <regex.h>
#include <unistd.h>

callback_entry external_callbacks[] = {
    {"^POST[[:space:]]/NAS/(LIST|GET|PUT|DEL|MKDIR)/([^ ]*)[[:space:]]+HTTP/1.1.*\r\nCookie: sessionId=([^ ]+)*([\r\n|\r|\n]|$)", http_NAS_routine}
};

int handle_external(int client_fd, char* buffer, int session_id_length, struct sockaddr_in* NAS_add, char* db_path) {
    
    regex_t regex;
    struct request_struct2 request;
    request.client_fd = client_fd;
    request.buffer = buffer;
    request.db_path = db_path;
    request.session_id_length = session_id_length;
    request.NAS_add = NAS_add;


    for(int i = 0; i < sizeof(external_callbacks)/sizeof(callback_entry); i++) {
        printf("Indeks: %d, %s\n", i, external_callbacks[i].regex);
        regcomp(&regex, external_callbacks[i].regex, REG_EXTENDED);
        if(regexec(&regex, buffer, 4, request.matches, 0) == 0) {
            external_callbacks[i].callback(&request);
            close(client_fd);
            return 0;
        }
    }
    close(client_fd);
    return -1;
}