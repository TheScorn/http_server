#ifndef EXTERNAL_HTTP_NAS_H
#define EXTERNAL_HTTP_NAS_H

#define URI_MAX_LEN_LIMIT 4096

struct request_struct2;

int http_NAS_routine(struct request_struct2* request);


#endif