#include "http_server_header.h"
#include "external_http_NAS.h"
#include <regex.h>
#include <unistd.h>

callback_entry external_callbacks[] = {
    {"^POST[[:space:]]/NAS/(LIST|GET|PUT|DEL|MKDIR)/([^ ]*)[[:space:]]+HTTP/1.1.*\r\nCookie: sessionId=([^ ]+)*([\r\n|\r|\n]|$)", http_NAS_routine}
};

/**
 * @brief external function handler
 * 
 * Function is used as an entry point for external handlers.
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * Function closes client_fd socket after execution.
 * 
 * @param buffer pointer to null-terminated string where request is stored.
 * 
 * @param session_id_len int describing length of session tokens.
 * 
 * @param NAS_add struct sockaddr_in where the address of NAS server is stored.
 * 
 * @param db_path pointer to null-terminated string describing path to database.
 * 
 * @return 0 if one of the callback functions executed successfully, -1 if no matches were found.
 */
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