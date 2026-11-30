#ifndef NEXUS_STREMIO_AUTH_H
#define NEXUS_STREMIO_AUTH_H

#include <stddef.h>

#define STREMIO_CODE_MAX 32
#define STREMIO_LINK_MAX 512
#define STREMIO_TOKEN_MAX 512
#define STREMIO_EMAIL_MAX 160
#define STREMIO_ERROR_MAX 192
#define STREMIO_RESPONSE_MAX (128 * 1024)

enum {
    STREMIO_AUTH_FAILED = -1,
    STREMIO_AUTH_PENDING = 0,
    STREMIO_AUTH_READY = 1
};

int stremio_network_init(void);
int stremio_http_get(const char *url, char *response, size_t response_cap,
                     size_t *response_size, int *http_status);
int stremio_http_download(const char *url, unsigned char *buffer, size_t buffer_cap,
                          size_t *response_size);
int stremio_create_link(char *code, size_t code_cap, char *link, size_t link_cap,
                        char *error, size_t error_cap);
int stremio_poll_link(const char *code, char *link_token, size_t token_cap,
                      char *error, size_t error_cap);
int stremio_login_with_token(const char *link_token, char *auth_key, size_t auth_cap,
                             char *email, size_t email_cap,
                             char *error, size_t error_cap);
int stremio_fetch_addons(const char *auth_key, int *addon_count,
                         char *error, size_t error_cap);
int stremio_save_auth_key(const char *auth_key);
int stremio_load_auth_key(char *auth_key, size_t auth_cap);

#endif
