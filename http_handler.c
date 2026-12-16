#include "http_server_header.h"
#include "PPHP.h"
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <sys/types.h>
#include <unistd.h>
#include <sys/socket.h>
#include <regex.h>
#include <stdbool.h>
#include <stdlib.h>
#include <time.h>

/**
 * @brief Function handling http clients after connection is established
 * 
 * To do
 * 
 * @param arg void pointer representing the struct of type handle_args_struct
 */
void *handle_client(void *arg) {
    
  
    chdir(PAGES);
    struct handle_args_struct* args = arg;
  

    bool NAS_connection = args->test_passed;
    bool verbose = args->verbose_init;
    int client_fd = args->client_fd;
    int session_id_length = args->session_id_length;
    int session_id_lifespan = args->session_id_lifespan;
    int uri_max_len = args->uri_max_len;
    struct sockaddr_in NAS_add;
    memcpy(&NAS_add, &(args->NAS_add), sizeof(struct sockaddr_in));



    free(args);

    //trzeba zaimplementować sprawdzanie typu połączenia
    //rozbić tą funkcję na kilka mniejszych
    //0: NONE - nierozpoznane połączenie
    //1: HTTP request
    //2: Login request
    //3: Logout request

    ////////////////////////////////////////////////////////////////

    int buffer_size = DEFAULT_BUFFER_SIZE;
    char* buffer = (char *)malloc(buffer_size * sizeof(char));
    //miejsce na przychodzącą wiad
    char* headers_end;
    //nowe podejście
    struct request_struct request;
    size_t body_bytes_recvd;
    int status = http_recv_parse(client_fd, &buffer, &request, buffer_size, uri_max_len, &body_bytes_recvd, &headers_end);
    if(status != 0) {
        free(buffer);
        close(client_fd);
        return NULL;
    }
    

    //ruleset for inner handlers

    // -> get
    //GET method
    //any path
    //version 1.0 or 1.1
    //content-len is not important
    //content-type is not important and ignored
    //body is ignored
    if(request.http_method == GET && (request.http_version == HTTP10 || request.http_version == HTTP11)) {
        http_get_routine(client_fd, buffer, request.uri_path, DB_PATH);
        close(client_fd);
        free(buffer);
        return NULL;
    }
    
    // -> login
    //POST method
    // uri = /
    //version 1.0 or 1.1
    //Content-Type is multipart/form-data
    //Content-Length is > 0
    else if(request.http_method == POST && (request.http_version == HTTP10 || request.http_version == HTTP11) && request.multipart_flags == 3 && request.content_length > 0 && request.uri_path == "/") {
         
    }

    /*
    regex_t regex;
    regmatch_t matches[2];

    //////////////////////////connection_type LOGIN
    regcomp(&regex, "^POST[[:space:]]+/[[:space:]]+HTTP/1\\.[01]\r?\n(.|\n)*Content-Type:[[:space:]]*multipart/form-data;[[:space:]]*boundary=([^\r\n]+)(.|\n)*name=\"login\"\r?\n\r?\n([^\r\n]+)(.|\n)*name=\"password\"\r?\n\r?\n([^\r\n]+)", REG_EXTENDED | REG_NEWLINE);
    if(regexec(&regex, buffer, 2, matches, 0) == 0) {
        http_login_routine(client_fd, buffer, session_id_length, session_id_lifespan, DB_PATH);
        close(client_fd);
        free(buffer);
        return NULL;
    }

    
    //sprawdzanie czy typ 3
    //POST bo GET nie powinno zmieniać stanu strony
    regcomp(&regex, "^POST[[:space:]]/logout[[:space:]]HTTP/1.1", REG_EXTENDED);
    if(regexec(&regex, buffer, 2, matches, 0) == 0) {
        http_logout_routine(client_fd, buffer, DB_PATH);
        close(client_fd);
        free(buffer);
        return NULL;
    }

    
    //sprawdzone wszystkie standardowe
    int status_external = handle_external(client_fd, buffer, session_id_length, &NAS_add, DB_PATH);
    if(status_external == 0) {
        return NULL;
    }
    */
    //sprawdzamy external

    //regcomp(&regex, "^POST[[:space:]]/NAS/(LIST|GET|PUT|DEL|MKDIR)/([^ ]*)[[:space:]]+HTTP/1.1.*\r\nCookie: sessionId=([^ ]+)*([\r\n|\r|\n]|$)", REG_EXTENDED);
    //regmatch_t NAS_matches[4];
    //if(regexec(&regex, buffer, 4, NAS_matches, 0) == 0) {
    //    http_NAS_routine(client_fd, buffer, NAS_matches, session_id_length, &NAS_add, DB_PATH);
    //    close(client_fd);
    //    return NULL;
    //}



    /////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    //nieznane requesty
    else {

        #ifdef DEBUG
        printf("DEBUG mode: else entered.");
        #endif


        if(verbose) {
            fprintf(stderr, "Unknown request, no data sent.\n");
        }

        send_http_400_Bad_Request(client_fd, "Unknown request.");

        close(client_fd);
        free(buffer);
        return NULL;
    }
    
    



    
    close(client_fd);
    return NULL;
}


