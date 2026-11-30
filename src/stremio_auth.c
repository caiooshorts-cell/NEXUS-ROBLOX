#include "stremio_auth.h"

#include <ctype.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <orbis/Http.h>
#include <orbis/Net.h>
#include <orbis/Ssl.h>
#include <orbis/Sysmodule.h>

#define JSMN_STATIC
#include "jsmn.h"

#define HTTP_USER_AGENT "Mozilla/5.0 (PLAYSTATION 4; NEXUS STREMIO)"
#define NET_POOL_SIZE (4 * 1024)
#define HTTP_BODY_LIMIT STREMIO_RESPONSE_MAX
#define LINK_CREATE_URL "https://link.stremio.com/api/v2/create?type=Create"
#define LINK_READ_PREFIX "https://link.stremio.com/api/v2/read?type=Read&code="
#define STREMIO_API_BASE "https://api.strem.io/api/"

static int g_net_pool = -1;
static int g_ssl_context = -1;
static int g_http_context = -1;
static int g_network_ready = 0;

static void copy_error(char *dst, size_t cap, const char *message) {
    if (!dst || cap == 0) return;
    snprintf(dst, cap, "%s", message ? message : "Erro desconhecido");
}

int stremio_network_init(void) {
    int ret;

    if (g_network_ready) return 1;

    ret = (int)sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
    if (ret < 0) {
        return 0;
    }
    ret = (int)sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_HTTP);
    if (ret < 0) {
        return 0;
    }
    ret = (int)sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SSL);
    if (ret < 0) {
        return 0;
    }

    ret = sceNetInit();
    if (ret < 0) return 0;

    g_net_pool = sceNetPoolCreate("nexusStremioNet", NET_POOL_SIZE, 0);
    if (g_net_pool < 0) return 0;

    g_ssl_context = sceSslInit(SSL_POOLSIZE);
    if (g_ssl_context < 0) return 0;

    g_http_context = sceHttpInit(g_net_pool, g_ssl_context, LIBHTTP_POOLSIZE);
    if (g_http_context < 0) return 0;

    g_network_ready = 1;
    return 1;
}

/*
 * HTTPS requests use the PS4 HTTP/SSL stack and its normal certificate
 * validation. No permissive SSL callback is installed.
 */
static int http_request(const char *url, int method, const char *post_body,
                        char *response, size_t response_cap, int *status_code, size_t *response_size) {
    int template_id = -1;
    int connection_id = -1;
    int request_id = -1;
    int ret = -1;
    int32_t status = 0;
    size_t body_len = post_body ? strlen(post_body) : 0;
    size_t total = 0;

    if (!g_network_ready || !url || !response || response_cap < 2) return -1;
    response[0] = '\0';
    if (status_code) *status_code = 0;
    if (response_size) *response_size = 0;

    template_id = sceHttpCreateTemplate(g_http_context, HTTP_USER_AGENT,
                                        ORBIS_HTTP_VERSION_1_1, 1);
    if (template_id < 0) goto cleanup;

    /* Cinemeta currently answers catalog requests with HTTP 307 redirects.
       Follow redirects so the PS4 reaches the final JSON response. */
    sceHttpSetAutoRedirect(template_id, 1);

    connection_id = sceHttpCreateConnectionWithURL(template_id, url, 1);
    if (connection_id < 0) goto cleanup;

    request_id = sceHttpCreateRequestWithURL(connection_id, method, url,
                                             (uint64_t)body_len);
    if (request_id < 0) goto cleanup;

    if (method == ORBIS_METHOD_POST) {
        ret = sceHttpAddRequestHeader(request_id, "Content-Type",
                                      "application/json", 0);
        if (ret < 0) goto cleanup;
        ret = sceHttpAddRequestHeader(request_id, "Accept",
                                      "application/json", 0);
        if (ret < 0) goto cleanup;
    }

    ret = sceHttpSendRequest(request_id, post_body, body_len);
    if (ret < 0) goto cleanup;

    ret = sceHttpGetStatusCode(request_id, &status);
    if (ret < 0) goto cleanup;
    if (status_code) *status_code = (int)status;

    for (;;) {
        int32_t bytes = sceHttpReadData(request_id,
                                        response + total,
                                        (uint32_t)(response_cap - total - 1));
        if (bytes < 0) {
            ret = -1;
            goto cleanup;
        }
        if (bytes == 0) break;
        total += (size_t)bytes;
        if (total >= response_cap - 1) {
            ret = -1;
            goto cleanup;
        }
    }

    response[total] = '\0';
    if (response_size) *response_size = total;
    ret = 0;

cleanup:
    if (request_id >= 0) sceHttpDeleteRequest(request_id);
    if (connection_id >= 0) sceHttpDeleteConnection(connection_id);
    if (template_id >= 0) sceHttpDeleteTemplate(template_id);
    return ret;
}

static int parse_json(const char *json, jsmntok_t *tokens, unsigned int cap) {
    jsmn_parser parser;
    int count;
    if (!json || !tokens) return -1;
    jsmn_init(&parser);
    count = jsmn_parse(&parser, json, strlen(json), tokens, cap);
    return count > 0 ? count : -1;
}

static int token_next(const jsmntok_t *tokens, int count, int index) {
    int end;
    if (index < 0 || index >= count) return count;
    end = tokens[index].end;
    index++;
    while (index < count && tokens[index].start < end) index++;
    return index;
}

static int token_equals(const char *json, const jsmntok_t *token,
                        const char *value) {
    size_t len;
    if (!json || !token || !value || token->start < 0 || token->end < token->start)
        return 0;
    len = (size_t)(token->end - token->start);
    return strlen(value) == len && memcmp(json + token->start, value, len) == 0;
}

static int object_get(const char *json, const jsmntok_t *tokens, int count,
                      int object_index, const char *wanted_key) {
    int i;
    if (object_index < 0 || object_index >= count ||
        tokens[object_index].type != JSMN_OBJECT) return -1;
    i = object_index + 1;
    while (i < count && tokens[i].start < tokens[object_index].end) {
        int value_index = i + 1;
        if (value_index >= count) return -1;
        if (token_equals(json, &tokens[i], wanted_key)) return value_index;
        i = token_next(tokens, count, value_index);
    }
    return -1;
}

static int copy_json_string(const char *json, const jsmntok_t *token,
                            char *output, size_t output_cap) {
    size_t in = 0, out = 0, len;
    if (!json || !token || !output || output_cap == 0 ||
        token->type != JSMN_STRING) return 0;
    len = (size_t)(token->end - token->start);
    while (in < len && out + 1 < output_cap) {
        char c = json[token->start + (int)in++];
        if (c == '\\' && in < len) {
            char escaped = json[token->start + (int)in++];
            switch (escaped) {
                case '"': c = '"'; break;
                case '\\': c = '\\'; break;
                case '/': c = '/'; break;
                case 'b': c = '\b'; break;
                case 'f': c = '\f'; break;
                case 'n': c = '\n'; break;
                case 'r': c = '\r'; break;
                case 't': c = '\t'; break;
                default: c = escaped; break;
            }
        }
        output[out++] = c;
    }
    output[out] = '\0';
    return in == len;
}

static int json_string_at(const char *json, jsmntok_t *tokens, int count,
                          int object_index, const char *key,
                          char *output, size_t output_cap) {
    int value_index = object_get(json, tokens, count, object_index, key);
    if (value_index < 0) return 0;
    return copy_json_string(json, &tokens[value_index], output, output_cap);
}

static int get_result_object(const char *json, jsmntok_t *tokens, int count) {
    int root = 0;
    int result = object_get(json, tokens, count, root, "result");
    if (result >= 0 && tokens[result].type == JSMN_OBJECT) return result;
    return root;
}

static int json_api_error(const char *json, jsmntok_t *tokens, int count,
                          char *error, size_t error_cap) {
    int root_error = object_get(json, tokens, count, 0, "error");
    if (root_error >= 0) {
        char message[STREMIO_ERROR_MAX];
        if (json_string_at(json, tokens, count, root_error, "message",
                           message, sizeof(message))) {
            copy_error(error, error_cap, message);
        } else {
            copy_error(error, error_cap, "A API do Stremio retornou um erro");
        }
        return 1;
    }
    return 0;
}

static int valid_code(const char *code) {
    size_t i, len;
    if (!code) return 0;
    len = strlen(code);
    if (len < 4 || len > 12) return 0;
    for (i = 0; i < len; ++i)
        if (!isalnum((unsigned char)code[i])) return 0;
    return 1;
}

int stremio_create_link(char *code, size_t code_cap, char *link, size_t link_cap,
                        char *error, size_t error_cap) {
    char response[8192];
    jsmntok_t tokens[512];
    int status = 0, count, result;
    if (!code || !link || code_cap == 0 || link_cap == 0) return 0;
    if (http_request(LINK_CREATE_URL, ORBIS_METHOD_GET, NULL,
                     response, sizeof(response), &status, NULL) != 0 || status != 200) {
        copy_error(error, error_cap, "Nao foi possivel solicitar codigo de vinculacao");
        return 0;
    }

    count = parse_json(response, tokens, 512);
    if (count < 1) {
        copy_error(error, error_cap, "Resposta de vinculacao invalida");
        return 0;
    }
    if (json_api_error(response, tokens, count, error, error_cap)) return 0;

    result = get_result_object(response, tokens, count);
    if (!json_string_at(response, tokens, count, result, "code", code, code_cap) ||
        !valid_code(code)) {
        copy_error(error, error_cap, "A API nao retornou um codigo valido");
        return 0;
    }

    if (!json_string_at(response, tokens, count, result, "link", link, link_cap)) {
        snprintf(link, link_cap, "https://link.stremio.com/%s", code);
    }
    return 1;
}

int stremio_poll_link(const char *code, char *link_token, size_t token_cap,
                      char *error, size_t error_cap) {
    char url[256];
    char response[8192];
    jsmntok_t tokens[512];
    int status = 0, count, result;
    if (!valid_code(code) || !link_token || token_cap == 0) {
        copy_error(error, error_cap, "Codigo de vinculacao invalido");
        return STREMIO_AUTH_FAILED;
    }
    snprintf(url, sizeof(url), "%s%s", LINK_READ_PREFIX, code);

    if (http_request(url, ORBIS_METHOD_GET, NULL,
                     response, sizeof(response), &status, NULL) != 0) {
        copy_error(error, error_cap, "Falha de rede ao verificar vinculacao");
        return STREMIO_AUTH_FAILED;
    }
    if (status == 404 || status == 202) return STREMIO_AUTH_PENDING;
    if (status != 200) {
        copy_error(error, error_cap, "Codigo expirado ou servico de vinculacao indisponivel");
        return STREMIO_AUTH_FAILED;
    }

    count = parse_json(response, tokens, 512);
    if (count < 1) return STREMIO_AUTH_PENDING;
    if (json_api_error(response, tokens, count, error, error_cap))
        return STREMIO_AUTH_PENDING;

    result = get_result_object(response, tokens, count);
    if (json_string_at(response, tokens, count, result, "authKey",
                       link_token, token_cap) && link_token[0]) {
        return STREMIO_AUTH_READY;
    }
    return STREMIO_AUTH_PENDING;
}

static int json_escape(const char *input, char *output, size_t cap) {
    size_t i, out = 0;
    if (!input || !output || cap == 0) return 0;
    for (i = 0; input[i] != '\0'; ++i) {
        unsigned char c = (unsigned char)input[i];
        if (c == '"' || c == '\\') {
            if (out + 2 >= cap) return 0;
            output[out++] = '\\';
            output[out++] = (char)c;
        } else if (c < 0x20) {
            if (out + 1 >= cap) return 0;
            output[out++] = ' ';
        } else {
            if (out + 1 >= cap) return 0;
            output[out++] = (char)c;
        }
    }
    output[out] = '\0';
    return 1;
}

int stremio_login_with_token(const char *link_token, char *auth_key, size_t auth_cap,
                             char *email, size_t email_cap,
                             char *error, size_t error_cap) {
    char url[128], body[1200], safe_token[1024], response[16384];
    jsmntok_t tokens[1024];
    int status = 0, count, result, user;
    if (!link_token || !link_token[0] || !auth_key || auth_cap == 0) return 0;
    if (!json_escape(link_token, safe_token, sizeof(safe_token))) {
        copy_error(error, error_cap, "Chave de vinculacao muito longa");
        return 0;
    }
    snprintf(url, sizeof(url), "%sloginWithToken", STREMIO_API_BASE);
    snprintf(body, sizeof(body), "{\"token\":\"%s\"}", safe_token);

    if (http_request(url, ORBIS_METHOD_POST, body,
                     response, sizeof(response), &status, NULL) != 0 || status != 200) {
        copy_error(error, error_cap, "Falha ao autenticar na conta Stremio");
        return 0;
    }
    count = parse_json(response, tokens, 1024);
    if (count < 1) {
        copy_error(error, error_cap, "Resposta de login invalida");
        return 0;
    }
    if (json_api_error(response, tokens, count, error, error_cap)) return 0;

    result = get_result_object(response, tokens, count);
    if (!json_string_at(response, tokens, count, result, "authKey",
                        auth_key, auth_cap) || !auth_key[0]) {
        copy_error(error, error_cap, "Login nao retornou chave de sessao");
        return 0;
    }

    if (email && email_cap) {
        user = object_get(response, tokens, count, result, "user");
        if (user >= 0) {
            if (!json_string_at(response, tokens, count, user, "email", email, email_cap))
                email[0] = '\0';
        } else {
            email[0] = '\0';
        }
    }
    return 1;
}

int stremio_fetch_addons(const char *auth_key, int *addon_count,
                         char *error, size_t error_cap) {
    char url[160], body[1200], safe_key[1024], response[STREMIO_RESPONSE_MAX];
    jsmntok_t *tokens;
    int status = 0, count, result, addons;
    FILE *file;
    if (!auth_key || !auth_key[0]) {
        copy_error(error, error_cap, "Conta Stremio nao autenticada");
        return 0;
    }
    if (!json_escape(auth_key, safe_key, sizeof(safe_key))) {
        copy_error(error, error_cap, "Chave de sessao invalida");
        return 0;
    }
    snprintf(url, sizeof(url), "%saddonCollectionGet", STREMIO_API_BASE);
    snprintf(body, sizeof(body), "{\"authKey\":\"%s\",\"update\":true}", safe_key);

    if (http_request(url, ORBIS_METHOD_POST, body,
                     response, sizeof(response), &status, NULL) != 0 || status != 200) {
        copy_error(error, error_cap, "Falha ao carregar os add-ons da conta");
        return 0;
    }

    tokens = (jsmntok_t *)malloc(sizeof(jsmntok_t) * 8192);
    if (!tokens) {
        copy_error(error, error_cap, "Memoria insuficiente ao ler add-ons");
        return 0;
    }
    count = parse_json(response, tokens, 8192);
    if (count < 1 || json_api_error(response, tokens, count, error, error_cap)) {
        free(tokens);
        if (count < 1) copy_error(error, error_cap, "Resposta de add-ons invalida");
        return 0;
    }

    result = get_result_object(response, tokens, count);
    addons = object_get(response, tokens, count, result, "addons");
    if (addons < 0 || tokens[addons].type != JSMN_ARRAY) {
        free(tokens);
        copy_error(error, error_cap, "A conta nao retornou uma lista de add-ons");
        return 0;
    }
    if (addon_count) *addon_count = tokens[addons].size;

    file = fopen("/data/nexus_stremio_addons.json", "wb");
    if (file) {
        fwrite(response, 1, strlen(response), file);
        fclose(file);
        chmod("/data/nexus_stremio_addons.json", 0600);
    }
    free(tokens);
    return 1;
}

int stremio_save_auth_key(const char *auth_key) {
    FILE *file;
    if (!auth_key || !auth_key[0]) return 0;
    file = fopen("/data/nexus_stremio_auth.key", "wb");
    if (!file) return 0;
    if (fwrite(auth_key, 1, strlen(auth_key), file) != strlen(auth_key)) {
        fclose(file);
        return 0;
    }
    fclose(file);
    chmod("/data/nexus_stremio_auth.key", 0600);
    return 1;
}

int stremio_load_auth_key(char *auth_key, size_t auth_cap) {
    FILE *file;
    size_t len;
    if (!auth_key || auth_cap < 2) return 0;
    auth_key[0] = '\0';
    file = fopen("/data/nexus_stremio_auth.key", "rb");
    if (!file) return 0;
    if (!fgets(auth_key, (int)auth_cap, file)) {
        fclose(file);
        auth_key[0] = '\0';
        return 0;
    }
    fclose(file);
    len = strlen(auth_key);
    while (len > 0 && (auth_key[len - 1] == '\n' || auth_key[len - 1] == '\r')) {
        auth_key[--len] = '\0';
    }
    return len > 0;
}


int stremio_http_get(const char *url, char *response, size_t response_cap,
                     size_t *response_size, int *http_status) {
    int status = 0;
    if (!url || !response || response_cap < 2 || !g_network_ready) return 0;
    if (http_request(url, ORBIS_METHOD_GET, NULL, response, response_cap,
                     &status, response_size) != 0) return 0;
    if (http_status) *http_status = status;
    return status == 200;
}

int stremio_http_download(const char *url, unsigned char *buffer, size_t buffer_cap,
                          size_t *response_size) {
    int status = 0;
    if (!url || !buffer || buffer_cap < 2 || !g_network_ready) return 0;
    if (http_request(url, ORBIS_METHOD_GET, NULL, (char *)buffer, buffer_cap,
                     &status, response_size) != 0) return 0;
    return status == 200 && response_size && *response_size > 0;
}
