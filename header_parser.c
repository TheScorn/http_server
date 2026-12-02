#include "http_server_header.h"
#include <string.h>
#include <strings.h>






int parse_headers(char* buffer, char* parse_pointer, struct request_struct* request, int session_id_length) {
    char* end;

    while(true) {
        if(strncasecmp(parse_pointer, "Cookie: sessionId=", 18) == 0) {
            parse_pointer += 18;
            
        }
    }
}