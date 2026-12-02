#include "http_server_header.h"
#include <string.h>
#include <sys/socket.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdbool.h>
#include <errno.h>
#include <limits.h>

//simple often used functions

/**
 * @brief Function for recieving requests
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @param buffer char double pointer to where requests shall be stored
 * 
 * @param buffer_size number of bytes in the buffer.
 * 
 * @return 0 if execution successful, -1 if error occured in recvs,
 * -2 if error occured in sends, -3, -4, -5 for errors in convert.
 */
int http_recv(int client_fd, char **buffer, int buffer_size) {

    //odbieramy część.
    //sprawdzamy czy przyszły już \r\n\r\n
    //jeśli tak - sprawdzamy czy przyszedł Content length
    //jeśli nie - uznajemy że cała wiadomość kończy się na \r\n\r\n
    //jeśli tak to sprawdzamy czy mamy na to miejsce i odbieramy po \r\n\r\n jeszcze dokładnie tyle bajtów
    //dodajemy \0
    size_t bytes_recvd = 0;
    char* headers_end;
    while(true) {
        ssize_t n = recv(client_fd, *buffer + bytes_recvd, buffer_size - bytes_recvd, 0);
        if(n <= 0) {

            return -1;
        }

        bytes_recvd += n;

        //sprawdzamy czy już przyszły nagłówki
        headers_end = strstr(*buffer, "\r\n\r\n");
        if(headers_end != NULL) {
            //nagłówki przyszły
            //Sprawdzamy czy przyszło Content-Length
            char* content_len_header = strstr(*buffer, "Content-Length: ");

            

            //Sprawdzamy czy przyszło Transfer-Encoding: chunked
            char* trasfer_chunked = strstr(*buffer, "Transfer-Encoding: chunked");

            if(content_len_header != NULL && trasfer_chunked != NULL) {
                if(send_http_400_Bad_Request(client_fd, "Headers: \"Transfer-Encoding: chunked\" and \"Content-Length:\" found in one request.\n") != 0) {
                    fprintf(stderr, "Error occured in http_recv while sending 400 Bad request");
                    return -2;
                }
            }

            if(content_len_header != NULL) {
                //jeśli jest content len
                //sprawdzamy ile ma mieć body
                //odbieramy jeszcze tyle ile brakuje
                //start liczby bajtów

                content_len_header += 16;
                char* len_end = strchr(content_len_header, '\r');

                //jeśli nie ma \r po content-len to zgłaszamy zły request
                if(len_end == NULL) {
                    if(send_http_400_Bad_Request(client_fd, NULL) != 0) {
                        fprintf(stderr, "Error occured in http_recv while sending 400 Bad request");
                        return -2;
                    }
                }

                size_t number_len = len_end - content_len_header;
                char number[number_len + 1];
                snprintf(number, sizeof(char) * (number_len + 1), "%s", content_len_header);


                char* end;

                size_t content_len = strtoul(number, &end, 10);
                if(content_len == 0 && end == number) {
                    fprintf(stderr, "Function convert: String was not a number.\n");
                    return -3;
                }
                else if(content_len == ULLONG_MAX && errno) {
                    fprintf(stderr, "Function convert: Value does not fit in unsigned long.\n");
                    return -4;
                }
                else if(*end) {
                    fprintf(stderr, "Function convert: str had garbage chars in the end.\n");
                    return -5;
                }

                //mamy długość kontentu
                size_t headers_len = headers_end + 4 - *buffer;

                size_t body_bytes_recved = bytes_recvd - headers_len;

                while(body_bytes_recved < content_len) {
                    n = recv(client_fd, *buffer + bytes_recvd, buffer_size - bytes_recvd, 0);
                    if(n <= 0) {
                        return -1;
                    }

                    body_bytes_recved += n;
                    bytes_recvd += n;   
                }

                *(*buffer + bytes_recvd) = '\0';

                return 0;

            }
            
            //sprawdzamy czy przyszło Transfer-Encoding: chunked
            else if(trasfer_chunked != NULL) {
                //jeśli jest transfer chunked to odbieramy według schematu
                
                //musimy sprawdzić czy w buforze jest już kolejny deskryptor długości
                
                //ale to może na później
                send_http_501_Not_Implemented(client_fd, "Transfer-Encoding: chunked can't be handled by the server on this version.");
                return 1;


            }

            else {
                //jeśli nie ma ani tego, ani tego to kończymy
                *headers_end = '\0'; //wyrzucamy \r\n\r\n z końcówki wiadomości
                return 0;
            }

        }


    }

}



/**
 * @brief Sending routine
 * 
 * Function checks strlen of message and, using while loop, sends all bytes
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @param message pointer to null-terminated string user want to send
 * 
 * @return 0 if execution was successful, -1 if error occured while sending.
 */
int send_routine(int client_fd, char* message) {
    
    size_t message_len = strlen(message);

    size_t total = 0;
    while(total < message_len) {
        ssize_t n  = send(client_fd, message + total, message_len - total, 0);
        if(n <= 0) {
            return -1;
        }
        total += n;
    }

    return 0;
}

/**
 * @brief HTTP Date
 * 
 * Function produces HTTP formated GMT date and time.
 * 
 * @param date address for the date
 * 
 * @return 0 if execution successful
 */
int http_current_time(char* date) {

    time_t t = time(NULL);
    struct tm tm = *localtime(&t);
    
    strftime(date, 50, "%a, %d %b %Y %H:%M:%S GMT", &tm);
    return 0;

}

/////////////////////////////////////////
//Informational 1xx
/////////////////////////////////////////



/////////////////////////////////////////
//Successful 2xx
/////////////////////////////////////////

/**
 * @brief Send 200 OK
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @param message pointer to null terminated string that describes message that came with 200 response.
 * If message is a NULL-pointer the 200 message will have no body.
 * 
 * @return 0 if execution was successful, -1 if error occured while sending.
 */
int send_http_200_OK(int client_fd, char* message) {
    char date[50];
    size_t message_len = 0;

    if(message != NULL) {
        message_len = strlen(message);
    }

    char response[250 + message_len];
    http_current_time(date);
    
    if(message != NULL) {
        snprintf(response, sizeof(char) * (250 + message_len),
            "HTTP/1.1 200 OK\r\n"
            "Date: %s\r\n"
            "Content-Type: application/json\r\n"
            "Content-Length: %zu\r\n\r\n"
            "%s", date, message_len, message);

    }
    else {
        snprintf(response, sizeof(char) * (250),
            "HTTP/1.1 200 OK\r\n"
            "Date: %s\r\n"
            "Content-Length: 0\r\n\r\n" , date);
    }

    if(send_routine(client_fd, response) != 0) {
        return -1;
    }

    return 0;
}

/**
 * @brief Send 200 OK and set Cookie
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @param session_id pointer to null-terminated string with session id stored.
 * 
 * @param session_id_lifespan int describing how long a token is viable in minutes.
 * 
 * @return 0 if execution was successful, -1 if error occured while sending.
 */
int send_http_200_OK_set_cookie(int client_fd, char* session_id, int session_id_lifespan) {
    int session_id_len = strlen(session_id);
    
    char date[50];
    char response[300 + session_id_len];

    http_current_time(date);

    snprintf(response, sizeof(char) * (300 + session_id_len), 
                                        "HTTP/1.1 200 OK\r\n"
                                        "Content-Length: 0\r\n"
                                        "Date: %s\r\n"
                                        "Connection: close\r\n"
                                        "Set-Cookie: sessionId=%s; Path=/; HttpOnly; SameSite=Lax; Max-Age=%d\r\n\r\n"
                                        , date, session_id, session_id_lifespan * 60);

    if(send_routine(client_fd, response) != 0) {
        return -1;
    }

    return 0;
}

/**
 * @brief Send 201 Created
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @param message pointer to null terminated string that describes message that came with 201 response.
 * If message is a NULL-pointer the 201 message will have no body.
 * 
 * @return 0 if execution was successful, -1 if error occured while sending.
 */
int send_http_201_Created(int client_fd, char* message) {
    char date[50];
    size_t message_len = 0;

    if(message != NULL) {
        message_len = strlen(message);
    }

    char response[250 + message_len];
    http_current_time(date);
    
    if(message != NULL) {
        snprintf(response, sizeof(char) * (250 + message_len),
            "HTTP/1.1 201 Created\r\n"
            "Date: %s\r\n"
            "Content-Type: application/json\r\n"
            "Content-Length: %zu\r\n\r\n"
            "%s", date, message_len, message);

    }
    else {
        snprintf(response, sizeof(char) * (250),
            "HTTP/1.1 201 Created\r\n"
            "Date: %s\r\n"
            "Content-Length: 0\r\n\r\n" , date);
    }

    if(send_routine(client_fd, response) != 0) {
        return -1;
    }

    return 0;
}


/////////////////////////////////////////
//Redirection 3xx
/////////////////////////////////////////

/**
 * @brief Redirect to main (with optional cookie clearing)
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @param clear_cookie boolean parameter that tells if clear-cookie header should be sent.
 * 
 * @return 0 if execution was successful, -1 if error occured inside send_routine.
 */
int send_http_302_Found_main(int client_fd, bool clear_cookie) {
    char response[250];
    char date[50];
    http_current_time(date);

    size_t response_len;

    if(clear_cookie) {
        snprintf(response, sizeof(char) * 250, "HTTP/1.1 302 Found\r\n"
                                                "Location: main_page.html\r\n"
                                                "Date: %s\r\n"
                                                "Set-Cookie: sessionId=; Max-Age=0; Path=/; HttpOnly; SameSite=Lax\r\n", date);
         
    }
    else {
        snprintf(response, sizeof(char) * 250, "HTTP/1.1 302 Found\r\n"
                                                "Date: %s\r\n"
                                                "Location: main_page.html", date);
    }

    if(send_routine(client_fd, response) != 0) {
        return -1;
    }
    return 0;
}

/**
 * @brief Redirect to login_page
 * 
 * Function is used when the user is not logged in and requests a resource that requires it.
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @param clear_cookie boolean parameter that tells if clear-cookie header should be sent.
 * 
 * @return 0 if execution was successful, -1 if error occured inside send_routine.
 */
int send_http_302_Found_login(int client_fd, bool clear_cookie) {
    char response[250];
    char date[50];
    
    size_t response_len;

    http_current_time(date);

    if(clear_cookie) {
        snprintf(response, sizeof(char) * 250,
            "HTTP/1.1 302 Found\r\n"
            "Location: /login_page.html\r\n"
            "Date: %s\r\n"
            "Set-Cookie: sessionId=; Max-Age=0; Path=/; HttpOnly; SameSite=Lax\r\n", date);
    }
    else {
        snprintf(response, sizeof(char) * 250,
            "HTTP/1.1 302 Found\r\n"
            "Date: %s\r\n"
            "Location: /login_page.html", date);  
    }
    
    if(send_routine(client_fd, response) != 0) {
        return -1;
    } 

    return 0;
}



//////////////////////////////////////////
//Client Error 4xx
//////////////////////////////////////////

/**
 * @brief Send Bad Request.
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @return 0 if execution was successful, -1 if error occured while sending.
 */
int send_http_400_Bad_Request(int client_fd, char* error) {
    char date[50];
    size_t error_len = 0;
    
    if(error != NULL) {
        error_len = strlen(error);
    }

    char response[250 + error_len]; 

    http_current_time(date);
    

    if(error != NULL) {
        snprintf(response, sizeof(char) * 250, "HTTP/1.1 400 Bad Request\r\n"
                                            "Date: %s\r\n"
                                            "Content-Type: text/plain\r\n"
                                            "Content-Length: %zu\r\n"
                                            "Connection: close\r\n"
                                            "\r\n"
                                            "%s", date, error_len, error);
    }
    else {
        snprintf(response, sizeof(char) * 250, "HTTP/1.1 400 Bad Request\r\n"
                                            "Date: %s\r\n"
                                            "Content-Length: 0\r\n"
                                            "Connection: close\r\n"
                                            "\r\n", date);
    }
    

    if(send_routine(client_fd, response) != 0) {
        return -1;
    }

    return 0;
}

/**
 * @brief Send 401 Unauthorized.
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @return 0 if execution was successful, -1 if error occured while sending.
 */
int send_http_401_Unauthorized(int client_fd) {
    char date[50];
    char response[250];
    http_current_time(date);

    snprintf(response, sizeof(char) * 250, "HTTP/1.1 401 Unauthorized\r\n"
                                            "Date: %s\r\n"
                                            "Content-Length: 0\r\n"
                                            "Connection: close\r\n\r\n", date);

    if(send_routine(client_fd, response) != 0) {
        return -1;
    }
    return 0;
}

/**
 * @brief Send 403 Forbidden
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @param error pointer to null terminated string that describes error that caused 403 response.
 * If error is a NULL-pointer the 403 message will have no body.
 * 
 * @return 0 if execution was successful, -1 if error occured while sending.
 */
int send_http_403_Forbidden(int client_fd, char* error) {
    char date[50];
    size_t error_len = 0;
    if(error != NULL) {
        error_len = strlen(error);
    }
    
    char response[250 + error_len];
    http_current_time(date);
    if(error != NULL) {
        snprintf(response, sizeof(char) * (250 + error_len),
                "HTTP/1.1 403 Forbidden\r\n"
                "Date: %s\r\n"
                "Content-Type: text/plain\r\n"
                "Content-Length: %zu\r\n"
                "Connection: close\r\n"
                "\r\n"
                "%s", date, error_len, error);
    }
    else {
        snprintf(response, sizeof(char) * (250),
                "HTTP/1.1 403 Forbidden\r\n"
                "Date: %s\r\n"
                "Content-Length: 0\r\n"
                "Connection: close\r\n"
                "\r\n", date);
    }
    

    if(send_routine(client_fd, response) != 0) {
        return -1;
    }

    return 0;
}

/**
 * @brief Send 404 Not Found.
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @return 0 if execution was successful, -1 if error occured while sending.
 */
int send_http_404_Not_Found(int client_fd) {
    char date[50];
    char response[300];

    

    http_current_time(date);

    snprintf(response, sizeof(char) * 200, "HTTP/1.1 404 Not Found\r\n"
                                            "Date: %s\r\n"
                                            "Content-Type: text/plain\r\n"
                                            "Content-Length: 13\r\n"
                                            "\r\n"
                                            "404 Not Found", date);

    if(send_routine(client_fd, response) != 0) {
        return -1;
    }
    return 0;
}

/**
 * @brief Send 414 Uri Too Long
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @param uri_max_len int describing max length of URI that the server will accept.
 * 
 * @return 0 if execution was successful, -1 if error occured while sending.
 */
int send_http_414_Request_URI_Too_Long(int client_fd, int uri_max_len) {
    char date[50];

    char body[100];
    char response[300];
    snprintf(body, sizeof(char) * 100, "URI exeeds the maximum allowed length of %d bytes.", uri_max_len);

    size_t len = strlen(body);

    http_current_time(date);

    snprintf(response, sizeof(char) * 300, "HTTP/1.1 414 URI Too Long\r\n"
                                            "Date: %s\r\n"
                                            "Content-Type: text/plain\r\n"
                                            "Content-Length: %zu\r\n"
                                            "Connection: close\r\n"
                                            "\r\n"
                                            "%s", date, len, body);

    if(send_routine(client_fd, response) != 0) {
        return -1;
    }

    return 0;
}



///////////////////////////////////////////
//Server Error 5xx
///////////////////////////////////////////

/**
 * @brief Send Internal Server Error message.
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @param error pointer to null-terminated error message. If this is a NULL-pointer, the response has no content body.
 * 
 * @return 0 if execution was successful, -1 if error occured while sending.
 */
int send_http_500_Internal_Server_Error(int client_fd, char* error) {
    char date[50];
    http_current_time(date);

    if(error != NULL) {
        size_t error_len = strlen(error);

        char response[300 + error_len];

        snprintf(response, sizeof(char) * (300 + error_len), "HTTP/1.1 500 Internal Server Error\r\n"
                                                            "Date: %s\r\n"
                                                            "Content-Type: text/plain; charset=utf-8\r\n"
                                                            "Content-Length: %zu\r\n"
                                                            "Connection: close\r\n"
                                                            "\r\n"
                                                            "%s", date, error_len, error);

        if(send_routine(client_fd, response) != 0) {
            return -1;
        }

    }   
    else {
        char response[250];

        snprintf(response, sizeof(char) * 250, "HTTP/1.1 500 Internal Server Error\r\n"
                                            "Date: %s\r\n"
                                            "Content-Length: 0\r\n"
                                            "Connection: close\r\n\r\n", date);

        
        if(send_routine(client_fd, response) != 0) {
            return -1;
        }
        return 0;
    }
}

/**
 * @brief Send Not Implemented message.
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @param error pointer to null-terminated error message. If this is a NULL-pointer, the response has no content body.
 * 
 * @return 0 if execution was successful, -1 if error occured while sending.
 */
int send_http_501_Not_Implemented(int client_fd, char* error) {
    char date[50];
    http_current_time(date);

    if(error != NULL) {
        size_t error_len = strlen(error);

        char response[300 + error_len];

        snprintf(response, sizeof(char) * (300 + error_len), "HTTP/1.1 501 Not Implemented\r\n"
                                                            "Date: %s\r\n"
                                                            "Content-Type: text/plain; charset=utf-8\r\n"
                                                            "Content-Length: %zu\r\n"
                                                            "Connection: close\r\n"
                                                            "\r\n"
                                                            "%s", date, error_len, error);

        if(send_routine(client_fd, response) != 0) {
            return -1;
        }

    }   
    else {
        char response[250];

        snprintf(response, sizeof(char) * 250, "HTTP/1.1 501 Not Implemented\r\n"
                                            "Date: %s\r\n"
                                            "Content-Length: 0\r\n"
                                            "Connection: close\r\n\r\n", date);

        
        if(send_routine(client_fd, response) != 0) {
            return -1;
        }
        return 0;
    }
}

/**
 * @brief Send 502 Bad Gateway.
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @return 0 if execution was successful, -1 if error occured while sending.
 */
int send_http_502_Bad_Gateway(int client_fd) {
    char date[50];
    char response[300];

    

    http_current_time(date);

    snprintf(response, sizeof(char) * 200, "HTTP/1.1 502 Bad Gateway\r\n"
                                            "Date: %s\r\n"
                                            "Content-Type: text/plain\r\n"
                                            "Content-Length: 0\r\n"
                                            "\r\n", date);

    if(send_routine(client_fd, response) != 0) {
        return -1;
    }
    return 0;
}

/**
 * @brief Send 503 Service Unavailable
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @param error pointer to null terminated string that describes error that caused 503 response.
 * If error is a NULL-pointer the 503 message will have no body.
 * 
 * @return 0 if execution was successful, -1 if error occured while sending.
 */
int send_http_503_Service_Unavailable(int client_fd, char* error) {
    char date[50];
    size_t error_len = 0;

    if(error != NULL) {
        error_len = strlen(error);
    }

    char response[250 + error_len];
    http_current_time(date);

    if(error != NULL) {
        snprintf(response, sizeof(char) * (250 + error_len),
                "HTTP/1.1 503 Service Unavailable\r\n"
                "Date: %s\r\n"
                "Content-Type: text/plain\r\n"
                "Content-Length: %zu\r\n"
                "Connection: close\r\n"
                "\r\n"
                "%s", date, error_len, error);
    }
    else {
        snprintf(response, sizeof(char) * (250),
                "HTTP/1.1 503 Service Unavailable\r\n"
                "Date: %s\r\n"
                "Content-Length: 0\r\n"
                "Connection: close\r\n"
                "\r\n", date);
    }

    if(send_routine(client_fd, response) != 0) {
        return -1;
    }

    return 0;

}

/**
 * @brief Send 505 HTTP Version Not Supported
 * 
 * @param client_fd socket descriptor - connection should be established before using this function.
 * 
 * @return 0 if execution was successful, -1 if error occured while sending.
 */
int send_http_505_HTTP_Version_Not_Supported(int client_fd) {
    char date[50];

    char response[250];
    http_current_time(date);


    snprintf(response, sizeof(char) * (250),
            "HTTP/1.1 505 HTTP Version Not Supported\r\n"
            "Date: %s\r\n"
            "Content-Length: 0\r\n"
            "Connection: close\r\n"
            "\r\n", date);
    

    if(send_routine(client_fd, response) != 0) {
        return -1;
    }

    return 0;

}
