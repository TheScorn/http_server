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
    char *buffer = (char *)malloc(buffer_size * sizeof(char));
    //miejsce na przychodzącą wiad


    int recv_status = http_recv(client_fd, &buffer, buffer_size);
    if(recv_status != 0) {
        free(buffer);
        close(client_fd);
        return NULL;
    }
    //odebranie wiad
    //ssize_t bytes_received = recv(client_fd, buffer, buffer_size, 0);
    //czy cokolwiek odebrane
    //if(bytes_received == 0) {
    //    free(buffer);
    //    close(client_fd);
    //    return NULL;
    //}
    
    //nowe podejście do parsowania wiadomości
    //parsujemy ją po kolei
    struct request_struct request;
    request.session_id = NULL;
    //Znajdujemy metodę GET, POST
    //Na inne (HEAD, PUT, DELETE, CONNECT, OPTIONS, TRACE)
    char* parse_pointer =  buffer;

    if(strncasecmp(parse_pointer, "GET", 3) == 0) {
        request.http_method = GET;
        parse_pointer += 4;
    }
    else if(strncasecmp(parse_pointer, "POST", 4) == 0) {
        request.http_method = POST;
        parse_pointer += 5;
    }
    else if(strncasecmp(parse_pointer, "HEAD", 4) == 0) {
        free(buffer);
        if(send_http_501_Not_Implemented(client_fd, "HEAD method is not implemented") != 0) {
            fprintf(stderr, "Error occured in 501 send.\n");
        }
        close(client_fd);
        return NULL;
    }
    else if(strncasecmp(parse_pointer, "PUT", 3) == 0) {
        free(buffer);
        if(send_http_501_Not_Implemented(client_fd, "PUT method is not implemented") != 0) {
            fprintf(stderr, "Error occured in 501 send.\n");
        }
        close(client_fd);
        return NULL;
    }
    else if(strncasecmp(parse_pointer, "DELETE", 6) == 0) {
        free(buffer);
        if(send_http_501_Not_Implemented(client_fd, "DELETE method is not implemented") != 0) {
            fprintf(stderr, "Error occured in 501 send.\n");
        }
        close(client_fd);
        return NULL;
    }
    else if(strncasecmp(parse_pointer, "CONNECT", 7) == 0) {
        free(buffer);
        if(send_http_501_Not_Implemented(client_fd, "CONNECT method is not implemented") != 0) {
            fprintf(stderr, "Error occured in 501 send.\n");
        }
        close(client_fd);
        return NULL;
    }
    else if(strncasecmp(parse_pointer, "OPTIONS", 7) == 0) {
        free(buffer);
        if(send_http_501_Not_Implemented(client_fd, "OPTIONS method is not implemented") != 0) {
            fprintf(stderr, "Error occured in 501 send.\n");
        }
        close(client_fd);
        return NULL;
    }
    else if(strncasecmp(parse_pointer, "TRACE", 5) == 0) {
        free(buffer);
        if(send_http_501_Not_Implemented(client_fd, "TRACE method is not implemented") != 0) {
            fprintf(stderr, "Error occured in 501 send.\n");
        }
        close(client_fd);
        return NULL;
    }
    else {
        free(buffer);
        if(send_http_400_Bad_Request(client_fd, "Unknown method") != 0) {
            fprintf(stderr, "Error occured in 400 send.\n");
        }
        close(client_fd);
        return NULL;
    }

    //mamy typ metody - wyszukujemy ścieżkę
    char* uri_end = strchr(parse_pointer, ' ');
    if(uri_end == NULL) {
        free(buffer);
        if(send_http_400_Bad_Request(client_fd, NULL) != 0) {
            fprintf(stderr, "Error occured in 400 send.\n");
        }
        close(client_fd);
        return NULL;
    }

    if(uri_end - parse_pointer > uri_max_len) {
        free(buffer);
        if(send_http_414_Request_URI_Too_Long(client_fd, uri_max_len) != 0) {
            fprintf(stderr, "Error occured in 414 send.\n");
        }
        close(client_fd);
        return NULL;
    }

    

    snprintf(request.uri_path, sizeof(char) * (uri_end - parse_pointer + 1), "%s", parse_pointer);
    parse_pointer = uri_end + 1;
    
    //sprawdzamy wersję protokołu
    if(strncasecmp(parse_pointer, "HTTP/1.0", 8) == 0 || strncasecmp(parse_pointer, "HTTP/1.1", 8) == 0) {
        parse_pointer += 10;
    }
    else {
        free(buffer);
        if(send_http_400_Bad_Request(client_fd, NULL) != 0) {
            fprintf(stderr, "Error occured in 400 send.\n");
        }
        close(client_fd);
        return NULL;
    }

    
    //miejsce na wyszukiwanie headerów




    if(request.http_method == GET) {
        http_get_routine(client_fd, buffer, request.uri_path, DB_PATH);
        close(client_fd);
        free(buffer);
        return NULL;
    }
    

    //te póki co zostawiamy bez nowego trybu

    //////////////////////sprawdzamy czy to typ 1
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


