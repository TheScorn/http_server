#include "http_server_header.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <limits.h>
#include <errno.h>

int http_method(char** parse_pointer, struct request_struct* request);
int http_parse_headers(char** parse_pointer, struct request_struct* request);
int skip_spaces(char** parse_pointer);
int trim_spaces(char* message);

/**
 * @brief Function for processing request method and headers
 * 
 * @param client_fd socket descriptor. Connection should be established on the socket before using this function.
 * 
 * @param request pointer to request_struct where information about the request should be stored.
 * 
 * @param buffer_size size of the buffer defined by the server.
 * 
 * @param uri_max_len maximum length of uri accepted by the server.
 * 
 * @param body_bytes_recvd pointer to size_t variable where number of recieved body bytes is stored.
 * If the body is empty this will be set to 0.
 * 
 * @param headers_end double char pointer to the last char of the message before the body.
 * 
 * @return 0 if execution was successful and the fields in request were set, -1 if a send or recv error occured,
 * -2 if an unknown http method was found, -3 if message ended on uri, -4 if uri was too long, -5 an unknown http version stamp was found,
 * -6 if an unknown header was found.
 */
int http_recv_parse(int client_fd, char** buffer, struct request_struct* request, int buffer_size, int uri_max_len, size_t* body_bytes_recvd, char** headers_end) {
    //bufor jest tworzony tutaj, by móc wprowadzać modyfikacje wewnątrz tej funkcji
    request->connection_keep_alive = false;
    request->content_length = 0; //jeśli nie będzie nagłówka to ustawiamy bezpieczne 0
    request->expect_continue = false;
    request->multipart_flags = 0;
    char status;
    
    //odbieramy w pętli i sprawdzamy czy przyszła już część z \r\n
    //tak samo jak w http_recv
    //gdy odbierzemy to, zaczynamy parsować wiadomość
    //zamiast wyszukiwać Content-Length lub Transfer-Encoding: chunked
    //sprawdzamy po kolei wszystkie nagłówki

    size_t total_bytes_recvd = 0;
    
    bool seeking_headers_end = true;

    char* parse_pointer = *buffer;

    while(seeking_headers_end) {
        ssize_t n = recv(client_fd, *buffer + total_bytes_recvd, buffer_size - total_bytes_recvd, 0);
        if(n <= 0) {
            return -1;
        }

        total_bytes_recvd += n;
        

        *headers_end = strstr(*buffer, "\r\n\r\n");

        
        
        if(*headers_end != NULL) {
            seeking_headers_end = false;
        }
        else if(*headers_end == NULL && total_bytes_recvd == buffer_size) {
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
    *body_bytes_recvd = total_bytes_recvd - (*headers_end + 4 - *buffer);
    *headers_end += 3;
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
    if(strncasecmp(*parse_pointer, "Accept:", 7) == 0) {
        //Ignore this header
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Host:", 5) == 0) {
        if(*Host_appeared) {
            //jeśli już był wcześniej ten nagłówek
            return -1;
        }
        
        *parse_pointer += 5;

        //Nowe podejście
        //Nie wiemy czy stoimy na pierwszym znaku czy nie
        skip_spaces(parse_pointer);

        //teraz stoimy na pewno
        //Hosta kopiujemy ale póki co nie będzie raczej obsługiwany
        char* host_end = strstr(*parse_pointer, "\r\n");
        if(host_end == NULL) {
            return -1;
        }
        else if(host_end - *parse_pointer >= DEFAULT_HOST_LEN) {
            return -1;
        }
        *host_end = '\0';
        sprintf(request->host, "%s", *parse_pointer);
        trim_spaces(request->host); //remove possible spaces at the back

        *Host_appeared = true;

        *parse_pointer = host_end + 2;

        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Cookie:", 7) == 0) {
        //poniewać cisteczka można wykorzystać do różnych rzeczy
        //tutaj przepisujemy całość
        //czy zgadza się nazwa tokenu i jej zawartośc sprawdzamy dopiero gdy zgadzać się będzie metoda i ścieżka
        *parse_pointer += 7;
        skip_spaces(parse_pointer);
        char* cookie_end = strstr(*parse_pointer, "\r\n");
        if(cookie_end == NULL) {
            return -1;
        }
        if(cookie_end - *parse_pointer >= DEFAULT_COOKIE_LEN) {
            return -1;
        }
        *cookie_end = '\0';
        sprintf(request->cookie, "%s", *parse_pointer);
        trim_spaces(request->cookie);
        *parse_pointer = cookie_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Accept-Charset:", 15) == 0) {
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
    else if(strncasecmp(*parse_pointer, "Accept-Encoding:", 16) == 0) {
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
    else if(strncasecmp(*parse_pointer, "Accept-Language:", 16) == 0) {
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
    else if(strncasecmp(*parse_pointer, "Authorization:", 14) == 0) {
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
    else if(strncasecmp(*parse_pointer, "Cache-Control:", 14) == 0) {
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
    else if(strncasecmp(*parse_pointer, "Connection:", 11) == 0) {
        *parse_pointer += 11;
        skip_spaces(parse_pointer);

        if(strncasecmp(*parse_pointer, "close", 5) == 0) {
            request->connection_keep_alive = false;
            *parse_pointer += 5;
            skip_spaces(parse_pointer);
            *parse_pointer += 2;
            return 0;
        }
        else if(strncasecmp(*parse_pointer, "keep-alive", 10) == 0) {
            request->connection_keep_alive = true;
            *parse_pointer += 10;
            skip_spaces(parse_pointer);
            *parse_pointer += 2;
            return 0;
        }
        else {
            return -1;
        }
    }
    else if(strncasecmp(*parse_pointer, "Content-Encoding:", 17) == 0) {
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
    else if(strncasecmp(*parse_pointer, "Content-Language:", 17) == 0) {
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
    else if(strncasecmp(*parse_pointer, "Content-Length:", 15) == 0) {
        *parse_pointer += 15;
        skip_spaces(parse_pointer);
        char* number_end = strstr(*parse_pointer, "\r\n"); //znajdujemy koniec
        if(number_end == NULL) {
            return -1;
        }
        *number_end = '\0'; //wstawiamy ogranicznik
        trim_spaces(*parse_pointer); //ustawimy lepszy bez kończących spacji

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
    else if(strncasecmp(*parse_pointer, "Content-Location:", 17) == 0) {
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Content-MD5:", 12) == 0) {
        //Można to obsługiwać ale podobno już jest wycofane
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Content-Type:", 13) == 0) {
        //powinniśmy sprawdzać jako pierwszy czy typ jest multipart/*
        //TODO
        //on pojawia się najczęściej i jest inaczej obsługiwany
        *parse_pointer += 13;
        skip_spaces(parse_pointer);
        //sprawdzamy czy typ jest multipart
        //jeśli nie to kopiujemy zawartość
        //(obsługą danych typów zajmie się być może inna funkcja)
        //jeśli tak to ustawiamy flagę
        if(strncasecmp(*parse_pointer, "multipart/", 10) == 0) { //obsługa typów multipart
            //flaga na bicie 0 odpowiada ogólnemu znalezieniu tego typu contentu
            request->multipart_flags |= (1<<0);

            *parse_pointer += 10;
            //robimy resztę porównań
            if(strncasecmp(*parse_pointer, "form-data", 9) == 0) {
                request->multipart_flags |= (1<<1); //2 bit mówi o form-data
                *parse_pointer += 9;
            }
            else if(strncasecmp(*parse_pointer, "byteranges", 10) == 0) {
                request->multipart_flags |= (1<<2); //3bit mówi o byteranges
                *parse_pointer += 10;
            }
            else if(strncasecmp(*parse_pointer, "mixed", 5) == 0) {
                request->multipart_flags |= (1<<3);
                *parse_pointer += 5;
            }
            else if(strncasecmp(*parse_pointer, "alternative", 11) == 0) {
                request->multipart_flags |= (1<<4);
                *parse_pointer += 11;
            }
            else if(strncasecmp(*parse_pointer, "related", 7) == 7) {
                request->multipart_flags |= (1<<5);
                *parse_pointer += 7;
            }
            else {
                return -1;
            }

            skip_spaces(parse_pointer);
            //w przypadku tego typu spodziewamy się znaleźć boundary gdzieś w tej linijce
            //inne pomijamy
            //wprowadzamy oganicznik
            char* header_end = strstr(*parse_pointer, "\r\n");
            if(header_end == NULL) {
                return -1;
            }
            *header_end = '\0';

            //szukamy w tym rzędzie boundary
            char* boundary = strstr(*parse_pointer, "boundary");
            if(boundary == NULL) {
                return -1; //jeśli nie ma to żądanie jest niepoprawne
            }
            *parse_pointer = boundary + 8;

            skip_spaces(parse_pointer);
            //tu powinniśmy być na =
            if(**parse_pointer != '=') {
                return -1;
            }
            if(*(*parse_pointer + 1) == '\0') { //musimy sprawdzić czy po = jest coś przed \0
                return -1;
            }
            *parse_pointer++; //dzięki temu to na pewno działa
            skip_spaces(parse_pointer); //jeśli tam była spacja to możemy znowu być na \0
            if(*(*parse_pointer + 1) == '\0') { //musimy sprawdzić czy po = jest coś przed \0
                return -1;
            }
            //tutaj teraz jesteśmy w miejscu gdzie się zaczyna boundary i wiemy że jest przynajmniej jeden znak

            boundary = *parse_pointer;
            
            while(true) { //parse jest na pierwszym miejscu bez spacji i nie ma tu \0
                *parse_pointer++;
                if(**parse_pointer == ' ' || **parse_pointer == '\t' || **parse_pointer == ';') {
                    **parse_pointer = '\0';
                    break;
                }
                else if(**parse_pointer == '\0') {
                    break;
                }

            }

            if(strlen(boundary) > 71) {
                return -1; //za długie boundary
            }

            sprintf(request->boundary, "%s", boundary);

            *parse_pointer = header_end + 2;
            return 0;
        }
        
        //inne typy
        char* header_end = strstr(*parse_pointer,"\r\n");
        if(header_end == NULL) {
            return -1;
        }
        if(header_end - *parse_pointer >= DEFUALT_CONTENT_TYPE_LEN) {
            return -1;
        }
        *header_end = '\0';

        sprintf(request->content_type, "%s", *parse_pointer);
        trim_spaces(request->content_type);
        *parse_pointer = header_end + 2;

    }
    else if(strncasecmp(*parse_pointer, "Date:", 5) == 0) { //TODO
        //TODO
        //Można pobawić się w sprawdzanie daty i zmienianie jej w timestamp
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Expect:", 7) == 0) {
        *parse_pointer += 7;
        skip_spaces(parse_pointer);
        if(strncasecmp(*parse_pointer, "100-continue", 12) != 0) {
            return -1;
        }
        request->expect_continue = true;
        *parse_pointer += 12;
        skip_spaces(parse_pointer);
        if(!(**parse_pointer == '\r' || *(*parse_pointer + 1) == '\n')) {
            return -1;
        }
        *parse_pointer += 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "From:", 5) == 0) {
        //po headerze jest mail, który teoretycznie prowadzi do użytkownika
        *parse_pointer += 5;
        skip_spaces(parse_pointer);
        char* mail_end = strstr(*parse_pointer, "\r\n");
        if(mail_end == NULL) {
            return -1;
        }
        if(mail_end - *parse_pointer >= DEFAULT_FROM_EMAIL_LEN) {
            return -1;
        }
        *mail_end = '\0';
        sprintf(request->from_email, "%s", *parse_pointer);
        trim_spaces(request->from_email);
        *parse_pointer = mail_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "If-Match:", 9) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "If-Modified-Since:", 18) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "If-None-Match:", 14) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "If-Range:", 9) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "If-Unmodified-Since:", 20) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Last-Modified:", 14) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Max-Forwards:", 13) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Pragma:", 7) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Proxy-Authorization:", 20) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Range:", 6) == 0) {
        //TODO Range do wysyłania części plików z NAS byłby spoko
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Referer:", 8) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "TE:", 3) == 0) {
        //TODO
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Trailer:", 8) == 0) {
        //TODO
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Transfer-Encoding:", 18) == 0) {
        //TODO sprawdzanie czy czasem nie jest chunked może być potrzebne
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Upgrade:", 8) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "User-Agent:", 11) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Vary:", 5) == 0) {
        //TODO można sprawdzać czy host się zgadza
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Via:", 4) == 0) {
        //TODO
        char* header_end = strstr(*parse_pointer, "\r\n");
        if(header_end == NULL) {
            return -1;
        }
        *parse_pointer = header_end + 2;
        return 0;
    }
    else if(strncasecmp(*parse_pointer, "Warning:", 8) == 0) {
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

/**
 * @brief Function sets pointer to a next field that is not a space or tab.
 * If parse pointer is already pointing to an address of a non-space char, the function does not modify it.
 * 
 * @param parse_pointer double char pointer to where potential skips need to happen.
 */
int skip_spaces(char** parse_pointer) {
    if(*parse_pointer == NULL) {
        return -1;
    }
    while(**parse_pointer == ' ' || **parse_pointer == '\t') {
        (*parse_pointer)++;
    }
    return 0;
}

/**
 * @brief Function for removing whitespaces from the back of a message
 * 
 * @param message char pointer to the message to be trimmed.
 */
int trim_spaces(char* message) {
    // a \0
    if(message == NULL) {
        return -1;
    }
    size_t message_len = strlen(message);
    char* message_end = message + message_len; //ustwiamy to na pozycji \0
    //cofamy się póki pozwala na to długość wiadomości i po cofnięciu zmieniamy pozycję message end jeśli ta
    while(message_len > 0) {
        //pozwala nam założyć że w wiadomości był jakiś znak poza \0
        //w tym wypadku możemy przestawić wskaźnik
        message_end--;
        if(!(*message_end == ' ' || *message_end == '\t')) {
            //jeśli znaleziony znak nie jest spacją i tabem to możemy ustawić poprzedni na \0
            *(message_end + 1) = '\0';
            return -1;
        }
        //jeśli był spacją to cofamy się dalej
        message_len--;
    }
    *message_end = '\0';
    return 0;
}

/**
 * @brief Function for finding specific string in a string limited bo other char
 * 
 * @param haystack char pointer to message
 * 
 * @param needle char pointer to message that needs to be found
 * 
 * @param until char pointer to memory address that will be interpreted as a limit of oparation
 */
char* next_char_until(char* buffer, char needle, char* until) {
    if(buffer == NULL || until == NULL) {
        return NULL;
    }
    char* step = buffer;
    while(true) {
        
        if(step == until) {
            return NULL;
        }
        if(*step == needle) {
            return step;
        }
        step++;

    }
}