#include "http_server_header.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <limits.h>
#include <errno.h>

int http_method(char** parse_pointer, struct request_struct* request);
int http_parse_headers(char** parse_pointer, struct request_struct* request);

int http_recv_parse(int client_fd, char** buffer, struct request_struct* request, int buffer_size, int uri_max_len, size_t* body_bytes_recvd) {
    //bufor jest tworzony tutaj, by móc wprowadzać modyfikacje wewnątrz tej funkcji
    request->connection_keep_alive = false;
    request->content_length = 0; //jeśli nie będzie nagłówka to ustawiamy bezpieczne 0
    request->expect_continue = false;
    char status;
    //odbieramy w pętli i sprawdzamy czy przyszła już część z \r\n
    //tak samo jak w http_recv
    //gdy odbierzemy to, zaczynamy parsować wiadomość
    //zamiast wyszukiwać Content-Length lub Transfer-Encoding: chunked
    //sprawdzamy po kolei wszystkie nagłówki

    size_t total_bytes_recvd = 0;
    char* headers_end;
    bool seeking_headers_end = true;

    char* parse_pointer = *buffer;

    while(seeking_headers_end) {
        ssize_t n = recv(client_fd, *buffer + total_bytes_recvd, buffer_size - total_bytes_recvd, 0);
        if(n <= 0) {
            return -1;
        }

        total_bytes_recvd += n;
        

        headers_end = strstr(*buffer, "\r\n\r\n");

        
        
        if(headers_end != NULL) {
            seeking_headers_end = false;
        }
        else if(headers_end == NULL && total_bytes_recvd == buffer_size) {
            //jeśli nie znaleziono końca a już mamy pełny bufor to wyrzucamy 1
            return -1; //zwracamy 1 gdy nagłówki nie zmieściły się w podstawowym buforze
        }
    }

    //Parsing po kolei
    //HTTP Method
    status = http_method(&parse_pointer, request);
    if(status == -1) {
        if(send_http_400_Bad_Request(client_fd, "Unknown method") != 0) {
            fprintf(stderr, "Error occured in 400 send.\n");
            return 1;
        }
        return -2; //zwracamy 2 gdy znaleziono nieznaną metodę
    }

    //potem sprawdzimy czy metoda jest obsługiwana
    //najlepiej w innym module

    //HTTP URI
    char* uri_end = strchr(parse_pointer, ' ');
    if(uri_end == NULL) {
        if(send_http_400_Bad_Request(client_fd, NULL) != 0) {
            fprintf(stderr, "Error occured in 400 send.\n");
            return 1;
        }
        return -3; // zwracamy -3 gdy nie znaleziono końca URI
    }
    else if(uri_end - parse_pointer > uri_max_len) {
        if(send_http_414_Request_URI_Too_Long(client_fd, uri_max_len) != 0) {
            fprintf(stderr, "Error occured in 414 send.\n");
            return 1;
        }
        return -4; // zwracamy -4 gdy uri było dłuższe niż w założeniach
    }

    snprintf(request->uri_path, sizeof(char) * (uri_end - parse_pointer + 1), "%s", parse_pointer);
    parse_pointer = uri_end + 1;


    //HTTP Version
    if(strncasecmp(parse_pointer, "HTTP/1.0", 8) == 0) {
        request->http_version = HTTP10;
        parse_pointer += 10;
    }
    else if(strncasecmp(parse_pointer, "HTTP/1.1", 8) == 0) {
        request->http_version = HTTP11;
        parse_pointer += 10;
    }
    else if(strncasecmp(parse_pointer, "HTTP/2", 6) == 0) {
        request->http_version = HTTP2;
        parse_pointer += 8;
    }
    else if(strncasecmp(parse_pointer, "HTTP/3", 6) == 0) {
        request->http_version = HTTP3;
        parse_pointer += 8;
    }
    else {
        if(send_http_400_Bad_Request(client_fd, "Server could not recognize HTTP version.") != 0) {
            fprintf(stderr, "Error occured in 400 send.\n");
            return 1;
        }
        return -5; // zwracamy -5 gdy nie rozpoznano wersji http
    }


    //HTTP Headers
    status = http_parse_headers(&parse_pointer, request);
    
    if(status == -1) {
        if(send_http_400_Bad_Request(client_fd, "Server could not parse headers successfully") != 0) {
            fprintf(stderr, "Error occured in 400 send after parsing headers.\n");
            return 1;
        }
        return -6;
    }

    //Żeby dobrze oddać sens streamowania do NAS tutaj trzeba przerwać
    //odbieranie body zostawiamy innym funkcjom. Trzeba jednak zachować bufor
    //bo może w nim być początek body
    //Wypada też policzyć ile bajtów body przyjęliśmy i to oddać żeby wiedzieć na później
    //mamy total_bytes_recvd
    //mamy content_len (być może ustawiony na zero)
    //być może mamy chunked

    //headers_end - buffer odda nam długość nagłówków
    //bytes_recv - długość nagłówków da nam ilość bajtów, które przyjęliśmy już z body
    *body_bytes_recvd = total_bytes_recvd - (headers_end + 4 - *buffer);

    return 0;
}

/*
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
*/

/**
 * @brief Method for distinguishing http method
 * 
 * @param parse_pointer pointer to where http method is placed.
 * After successful execution this pointer is incremented by n + 1
 * where n is length in chars of method found
 * 
 * @param request request_struct pointer to where method should be saved
 * 
 * @return 0 if method successfully assigned,-1 if buffor contained unknown string
 */
int http_method(char** parse_pointer, struct request_struct* request) {
    if(strncasecmp(*parse_pointer, "GET ", 4) == 0) {
        request->http_method = GET;
        *parse_pointer += 4;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "POST ", 5) == 0) {
        request->http_method = POST;
        *parse_pointer += 5;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "HEAD ", 5) == 0) {
        request->http_method = HEAD;
        *parse_pointer += 5;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "PUT ", 4) == 0) {
        request->http_method = PUT;
        *parse_pointer += 4;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "DELETE ", 7) == 0) {
        request->http_method = DELETE;
        *parse_pointer += 7;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "CONNECT ", 8) == 0) {
        request->http_method = CONNECT;
        *parse_pointer += 8;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "OPTIONS ", 8) == 0) {
        request->http_method = OPTIONS;
        *parse_pointer += 8;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "TRACE ", 6) == 0) {
        request->http_method=TRACE;
        *parse_pointer += 6;
        return 0;
    }
    else {
        return -1;
    }
}


/**
 * @brief parse one header
 * 
 * @param parse_pointer double char pointer to where next header is saved.
 * If execution is successful this pointer is moved to the start of next header.
 * 
 * @param request request_struct pointer to where info about header should be placed
 * 
 * @return 0 if execution successful, -1 if request was malformed in headers field, 
 */
int http_header_single(char** parse_pointer, struct request_struct* request, bool* Host_appeared) {
    if(strncasecmp(*parse_pointer, "Accept: ", 8) == 0) {
        //TODO
        //Accept header
        //i tak trzeba znaleźć kolejny header
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Accept-Charset: ", 16) == 0) {
        //TODO
        //Accept-Charset
        //header jest deprecated, nie powinno się go używać
        //Serwery powinny go ignorować
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Accept-Encoding: ", 17) == 0) {
        //TODO
        //Accept-Encoding
        //header opisuje jakie rodzaje kompresji obsługuje klient
        //serwer może wykorzystać jedną z nich
        //Można zaimplementować jakąś kompresję ale to nie teraz
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Accept-Language: ", 17) == 0) {
        //TODO
        //Accept-Language
        //header opisuje preferencje językowe
        //Póki co nie ma planów wspierania wielu języków
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Authorization: ", 15) == 0) {
        //TODO
        //Authorization
        //póki co nie obsługujemy innych schematów autoryzacji
        //być może da się coś z tego potem zrobić
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Cache-Control: ", 15) == 0) {
        //TODO
        //Cache-Control
        //Można obsługiwać w tą stronę
        //Być może na kiedyś
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Connection: ", 12) == 0) {
        *parse_pointer += 12;
        if(strncasecmp(*parse_pointer, "close", 5) == 0) {
            request->connection_keep_alive = false;
            *parse_pointer += 7;
            return 0;
        }
        else if(strncasecmp(*parse_pointer, "keep-alive", 10) == 0) {
            request->connection_keep_alive = true;
            *parse_pointer += 12;
            return 0;
        }
        else {
            return -1;
        }
    }
    else if(strncasecmp(*parse_pointer, "Content-Encoding: ", 18) == 0) {
        //TODO
        //Wprowadzenie dekodowania i wysyłania jak można kodować
        //Sprawdzanie czy argumenty są poprawne
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Content-Language: ", 18) == 0) {
        //TODO
        //Wprowadzenie dekodowania i wysyłania jak można kodować
        //Sprawdzanie czy argumenty są poprawne
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Content-Length: ", 16) == 0) {
        *parse_pointer += 16;
        char* number_end = strchr(*parse_pointer, '\r');
        if(number_end == NULL) {
            return -1;
        }
        *number_end = '\0';

        char* end;

        request->content_length = strtoul(*parse_pointer, &end, 10);
        if(request->content_length == 0 && end == *parse_pointer) {
            return -1;
        }
        else if(request->content_length == ULLONG_MAX && errno) {
            return -1;
        }
        else if(*end) {
            return -1;
        }

        *parse_pointer = number_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Content-Location: ", 18) == 0) {
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Content-MD5: ", 13) == 0) {
        //Można to obsługiwać ale podobno już jest wycofane
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Content-Type: ", 14) == 0) {
        //Można to obsługiwać
        //Nie wiem jak serwer miałby na to reagować
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Date: ", 6) == 0) {
        //Można pobawić się w sprawdzanie daty i zmienianie jej w timestamp
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Expect: 100-continue\r\n", 22) == 0) {
        //Można to obsługiwać ale podobno już jest wycofane
        request->expect_continue = true;
        *parse_pointer += 22;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "From: ", 6) == 0) {
        //po headerze jest mail, który teoretycznie prowadzi do użytkownika
        *parse_pointer += 6;
        char* mail_end = strchr(*parse_pointer, '\r');
        if(mail_end == NULL) {
            return -1;
        }
        *mail_end = '\0';
        sprintf(request->from_email, "%s", *parse_pointer);
        *parse_pointer = mail_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Host: ", 6) == 0) {
        if(*Host_appeared) {
            //jeśli już był wcześniej ten nagłówek
            return -1;
        }
        *Host_appeared = true;
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "If-Match: ", 10) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "If-Modified-Since: ", 19) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "If-None-Match: ", 15) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "If-Range: ", 10) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "If-Unmodified-Since: ", 21) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Last-Modified: ", 15) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Max-Forwards: ", 14) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Pragma: ", 8) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Proxy-Authorization: ", 21) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Range: ", 7) == 0) {
        //TODO Range do wysyłania części plików z NAS byłby spoko
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Referer: ", 9) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "TE: ", 4) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Trailer: ", 9) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Transfer-Encoding: ", 19) == 0) {
        //TODO sprawdzanie czy czasem nie jest chunked może być potrzebne
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Upgrade: ", 9) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "User-Agent: ", 12) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Vary: ", 6) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Via: ", 5) == 0) {
        //TODO
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Warning: ", 9) == 0) {
        //Deprecated, nie powinien być używany
        //ignorujemy
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else {
        return -1;
    }
}

int http_parse_headers(char** parse_pointer, struct request_struct* request) {
    bool Host_appeared = false;

    //parse_pointer powinien wskazywać na początek nagłówków lub 
    //na kolejny zestaw znaków \r\n
    char status;

    while(true) {
        if(**parse_pointer == '\r' && *(*parse_pointer + 1) == '\n') {
            break; //kończymy parsowanie headerów
        }

        status = http_header_single(parse_pointer, request, &Host_appeared);
        if(status == -1) {
            return -1;
        }
    }
    return 0;

}