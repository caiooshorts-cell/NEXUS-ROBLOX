#include "stremio_catalog.h"
#include "stremio_auth.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define JSMN_STATIC
#include "jsmn.h"

#define CINEMETA_BASE "https://v3-cinemeta.strem.io"
#define ADDON_COLLECTION_FILE "/data/nexus_stremio_addons.json"
#define CATALOG_RESPONSE_CAP STREMIO_RESPONSE_MAX
#define ADDON_MAX_REQUESTS 10

static void set_error(char *dst, size_t cap, const char *value) {
    if (dst && cap) snprintf(dst, cap, "%s", value ? value : "");
}

static int parse_json(const char *json, jsmntok_t *tokens, unsigned int cap) {
    jsmn_parser parser;
    int count;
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

static int token_equals(const char *json, const jsmntok_t *token, const char *value) {
    size_t len;
    if (!json || !token || !value || token->start < 0 || token->end < token->start)
        return 0;
    len = (size_t)(token->end - token->start);
    return strlen(value) == len && memcmp(json + token->start, value, len) == 0;
}

static int object_get(const char *json, const jsmntok_t *tokens, int count,
                      int object_index, const char *key) {
    int i;
    if (object_index < 0 || object_index >= count ||
        tokens[object_index].type != JSMN_OBJECT) return -1;
    i = object_index + 1;
    while (i < count && tokens[i].start < tokens[object_index].end) {
        int value = i + 1;
        if (value >= count) return -1;
        if (token_equals(json, &tokens[i], key)) return value;
        i = token_next(tokens, count, value);
    }
    return -1;
}

static int copy_string(const char *json, const jsmntok_t *token,
                       char *out, size_t cap) {
    size_t in = 0, used = 0, len;
    if (!json || !token || !out || cap == 0 || token->type != JSMN_STRING)
        return 0;
    len = (size_t)(token->end - token->start);
    while (in < len && used + 1 < cap) {
        char c = json[token->start + (int)in++];
        if (c == '\\' && in < len) {
            char e = json[token->start + (int)in++];
            switch (e) {
                case '"': c = '"'; break;
                case '\\': c = '\\'; break;
                case '/': c = '/'; break;
                case 'b': c = '\b'; break;
                case 'f': c = '\f'; break;
                case 'n': c = '\n'; break;
                case 'r': c = '\r'; break;
                case 't': c = '\t'; break;
                default: c = e; break;
            }
        }
        out[used++] = c;
    }
    out[used] = '\0';
    return in == len;
}

static int string_field(const char *json, const jsmntok_t *tokens, int count,
                        int object, const char *key, char *out, size_t cap) {
    int value = object_get(json, tokens, count, object, key);
    if (value < 0) return 0;
    return copy_string(json, &tokens[value], out, cap);
}

static int root_result(const char *json, const jsmntok_t *tokens, int count) {
    int result = object_get(json, tokens, count, 0, "result");
    if (result >= 0 && tokens[result].type == JSMN_OBJECT) return result;
    return 0;
}

static int contains_ci(const char *haystack, const char *needle) {
    size_t n;
    if (!haystack || !needle || !needle[0]) return 0;
    n = strlen(needle);
    for (; *haystack; ++haystack) {
        size_t i;
        for (i = 0; i < n && haystack[i] &&
             tolower((unsigned char)haystack[i]) == tolower((unsigned char)needle[i]); ++i) {}
        if (i == n) return 1;
    }
    return 0;
}

static int is_sport_text(const char *text) {
    static const char *words[] = {
        "futebol", "football", "soccer", "sport", "sports", "campeonato",
        "brasileirao", "copa", "uefa", "fifa", "premier league", "libertadores",
        "champions league", "serie a", "serie b", "goal", "match", "partida"
    };
    size_t i;
    if (!text) return 0;
    for (i = 0; i < sizeof(words) / sizeof(words[0]); ++i)
        if (contains_ci(text, words[i])) return 1;
    return 0;
}

static int catalog_add(NexusCatalog *catalog, const NexusCatalogItem *item) {
    int i;
    if (!catalog || !item || !item->id[0] || !item->name[0]) return 0;
    for (i = 0; i < catalog->count; ++i) {
        if (strcmp(catalog->items[i].id, item->id) == 0) return 0;
    }
    if (catalog->count >= NEXUS_CATALOG_ITEMS) return 0;
    catalog->items[catalog->count++] = *item;
    return 1;
}

static void read_genres(const char *json, const jsmntok_t *tokens, int count,
                        int object, char *out, size_t cap) {
    int array = object_get(json, tokens, count, object, "genres");
    int i, used = 0;
    out[0] = '\0';
    if (array < 0 || tokens[array].type != JSMN_ARRAY) return;
    i = array + 1;
    while (i < count && tokens[i].start < tokens[array].end && used + 2 < (int)cap) {
        char genre[40];
        if (copy_string(json, &tokens[i], genre, sizeof(genre)) && genre[0]) {
            int n = snprintf(out + used, cap - (size_t)used, "%s%s",
                             used ? " / " : "", genre);
            if (n < 0 || (size_t)n >= cap - (size_t)used) break;
            used += n;
        }
        i = token_next(tokens, count, i);
    }
}

static int parse_metas(const char *json, NexusCatalog *catalog,
                       const char *default_type, int sports_only,
                       int allow_all_sports) {
    jsmntok_t *tokens;
    int count, array, i, added = 0;
    tokens = (jsmntok_t *)malloc(sizeof(jsmntok_t) * 12000);
    if (!tokens) return 0;
    count = parse_json(json, tokens, 12000);
    if (count < 1) {
        free(tokens);
        return 0;
    }
    array = object_get(json, tokens, count, 0, "metas");
    if (array < 0) array = object_get(json, tokens, count, 0, "metasDetailed");
    if (array < 0 || tokens[array].type != JSMN_ARRAY) {
        int result = root_result(json, tokens, count);
        array = object_get(json, tokens, count, result, "metas");
        if (array < 0) array = object_get(json, tokens, count, result, "metasDetailed");
    }
    if (array < 0 || tokens[array].type != JSMN_ARRAY) {
        free(tokens);
        return 0;
    }

    i = array + 1;
    while (i < count && tokens[i].start < tokens[array].end &&
           catalog->count < NEXUS_CATALOG_ITEMS) {
        if (tokens[i].type == JSMN_OBJECT) {
            NexusCatalogItem item;
            char sport_text[512];
            memset(&item, 0, sizeof(item));
            string_field(json, tokens, count, i, "id", item.id, sizeof(item.id));
            string_field(json, tokens, count, i, "type", item.type, sizeof(item.type));
            if (!item.type[0] && default_type)
                snprintf(item.type, sizeof(item.type), "%s", default_type);
            string_field(json, tokens, count, i, "name", item.name, sizeof(item.name));
            string_field(json, tokens, count, i, "poster", item.poster, sizeof(item.poster));
            string_field(json, tokens, count, i, "background", item.background, sizeof(item.background));
            string_field(json, tokens, count, i, "releaseInfo",
                         item.release_info, sizeof(item.release_info));
            string_field(json, tokens, count, i, "imdbRating", item.rating, sizeof(item.rating));
            string_field(json, tokens, count, i, "description",
                         item.description, sizeof(item.description));
            read_genres(json, tokens, count, i, item.genres, sizeof(item.genres));
            snprintf(sport_text, sizeof(sport_text), "%s %s %s %s",
                     item.name, item.genres, item.description, default_type ? default_type : "");
            if ((!sports_only || allow_all_sports || is_sport_text(sport_text)) &&
                catalog_add(catalog, &item)) added++;
        }
        i = token_next(tokens, count, i);
    }
    free(tokens);
    return added;
}

static int fetch_cinemeta(NexusCatalog *catalog, const char *type,
                          const char *id, const char *extra) {
    char url[512];
    char *response;
    size_t response_size = 0;
    int status = 0, ok;
    if (extra && extra[0])
        snprintf(url, sizeof(url), CINEMETA_BASE "/catalog/%s/%s/%s.json",
                 type, id, extra);
    else
        snprintf(url, sizeof(url), CINEMETA_BASE "/catalog/%s/%s.json", type, id);
    response = (char *)malloc(CATALOG_RESPONSE_CAP);
    if (!response) return 0;
    ok = stremio_http_get(url, response, CATALOG_RESPONSE_CAP, &response_size, &status);
    if (ok && response_size > 0)
        parse_metas(response, catalog, type, 0, 0);
    free(response);
    return ok ? 1 : 0;
}

static int read_addon_collection(char **json_out) {
    FILE *file;
    long size;
    char *data;
    *json_out = NULL;
    file = fopen(ADDON_COLLECTION_FILE, "rb");
    if (!file) return 0;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return 0; }
    size = ftell(file);
    if (size <= 0 || size >= CATALOG_RESPONSE_CAP) { fclose(file); return 0; }
    rewind(file);
    data = (char *)malloc((size_t)size + 1);
    if (!data) { fclose(file); return 0; }
    if (fread(data, 1, (size_t)size, file) != (size_t)size) {
        free(data); fclose(file); return 0;
    }
    fclose(file);
    data[size] = '\0';
    *json_out = data;
    return 1;
}

static int make_catalog_url(const char *transport, const char *type,
                            const char *id, char *out, size_t cap) {
    const char *manifest, *query;
    size_t base_len;
    if (!transport || !type || !id || !out || cap == 0) return 0;
    manifest = strstr(transport, "/manifest.json");
    if (!manifest) return 0;
    base_len = (size_t)(manifest - transport);
    query = strchr(manifest, '?');
    if (query) {
        int n = snprintf(out, cap, "%.*s/catalog/%s/%s.json%s",
                         (int)base_len, transport, type, id, query);
        return n > 0 && (size_t)n < cap;
    }
    {
        int n = snprintf(out, cap, "%.*s/catalog/%s/%s.json",
                         (int)base_len, transport, type, id);
        return n > 0 && (size_t)n < cap;
    }
}

static int fetch_account_catalogs(NexusCatalog *catalog, int sports_only) {
    char *json = NULL;
    jsmntok_t *tokens;
    int count, result, addons, i, requests = 0, added = 0;
    if (!read_addon_collection(&json)) return 0;
    tokens = (jsmntok_t *)malloc(sizeof(jsmntok_t) * 16000);
    if (!tokens) { free(json); return 0; }
    count = parse_json(json, tokens, 16000);
    if (count < 1) { free(tokens); free(json); return 0; }
    result = root_result(json, tokens, count);
    addons = object_get(json, tokens, count, result, "addons");
    if (addons < 0 || tokens[addons].type != JSMN_ARRAY) {
        free(tokens); free(json); return 0;
    }

    i = addons + 1;
    while (i < count && tokens[i].start < tokens[addons].end &&
           requests < ADDON_MAX_REQUESTS && catalog->count < NEXUS_CATALOG_ITEMS) {
        if (tokens[i].type == JSMN_OBJECT) {
            int manifest = object_get(json, tokens, count, i, "manifest");
            int catalogs = object_get(json, tokens, count, manifest, "catalogs");
            char transport[768];
            if (manifest >= 0 && catalogs >= 0 && tokens[catalogs].type == JSMN_ARRAY &&
                string_field(json, tokens, count, i, "transportUrl",
                             transport, sizeof(transport))) {
                int j = catalogs + 1;
                while (j < count && tokens[j].start < tokens[catalogs].end &&
                       requests < ADDON_MAX_REQUESTS &&
                       catalog->count < NEXUS_CATALOG_ITEMS) {
                    if (tokens[j].type == JSMN_OBJECT) {
                        char type[32], id[96], name[96], route[1200];
                        int is_tv, is_sport_catalog, should_fetch;
                        type[0] = id[0] = name[0] = '\0';
                        string_field(json, tokens, count, j, "type", type, sizeof(type));
                        string_field(json, tokens, count, j, "id", id, sizeof(id));
                        string_field(json, tokens, count, j, "name", name, sizeof(name));
                        is_tv = strcmp(type, "tv") == 0 || strcmp(type, "channel") == 0;
                        is_sport_catalog = is_sport_text(name) || is_sport_text(id);
                        should_fetch = sports_only ? (is_tv || is_sport_catalog) : is_tv;
                        if (should_fetch && id[0] &&
                            make_catalog_url(transport, type, id, route, sizeof(route))) {
                            char *response = (char *)malloc(CATALOG_RESPONSE_CAP);
                            size_t response_size = 0;
                            int status = 0;
                            if (response) {
                                if (stremio_http_get(route, response, CATALOG_RESPONSE_CAP,
                                                     &response_size, &status) && response_size > 0) {
                                    int sports_filter = sports_only && !is_sport_catalog;
                                    added += parse_metas(response, catalog, type,
                                                         sports_filter, is_sport_catalog);
                                }
                                free(response);
                            }
                            requests++;
                        }
                    }
                    j = token_next(tokens, count, j);
                }
            }
        }
        i = token_next(tokens, count, i);
    }
    free(tokens);
    free(json);
    return added;
}

static const char *category_genre(int category) {
    static const char *genres[NEXUS_CATALOG_COUNT] = {
        "action","adventure","animation","biography","comedy","crime",
        "documentary","drama","family","fantasy","history","horror",
        "mystery","romance","sci-fi","sport","thriller","war","western",
        "reality-tv","talk-show","game-show","","","","","","",""
    };
    if (category<0 || category>=NEXUS_CATALOG_COUNT) return "";
    return genres[category];
}

static int media_category_match(const NexusCatalogItem *item, int category,
                                const char *catalog_name, const char *catalog_id) {
    const char *genre=category_genre(category);
    int type_ok=1;
    if (category==NEXUS_CAT_POPULAR_MOVIES || category==NEXUS_CAT_TOP_MOVIES)
        type_ok=strcmp(item->type,"movie")==0;
    else if (category==NEXUS_CAT_POPULAR_SERIES || category==NEXUS_CAT_TOP_SERIES ||
             category==NEXUS_CAT_REALITY_TV || category==NEXUS_CAT_TALK_SHOW ||
             category==NEXUS_CAT_GAME_SHOW)
        type_ok=strcmp(item->type,"series")==0;
    else if (category==NEXUS_CAT_RELEASES)
        type_ok=strcmp(item->type,"movie")==0 || strcmp(item->type,"series")==0;
    if (!type_ok) return 0;
    if (!genre || !genre[0]) return 1;
    return contains_ci(item->genres,genre) ||
           contains_ci(catalog_name,genre) ||
           contains_ci(catalog_id,genre) ||
           (category==NEXUS_CAT_SCI_FI &&
            (contains_ci(item->genres,"science fiction") ||
             contains_ci(catalog_name,"science fiction"))) ||
           (category==NEXUS_CAT_SPORT &&
            (contains_ci(item->genres,"sports") ||
             is_sport_text(item->name) || is_sport_text(item->description)));
}

/* All movie/series shelves are sourced from the user's installed add-ons.
   Each manifest catalog is queried using its own transport URL and catalog ID. */
static int fetch_addon_media_catalogs(NexusCatalog *catalog, int category) {
    char *json=NULL;
    jsmntok_t *tokens;
    int count,result,addons,i,requests=0,added=0;
    if (!read_addon_collection(&json)) return 0;
    tokens=(jsmntok_t *)malloc(sizeof(jsmntok_t)*16000);
    if (!tokens) { free(json); return 0; }
    count=parse_json(json,tokens,16000);
    if (count<1) { free(tokens); free(json); return 0; }
    result=root_result(json,tokens,count);
    addons=object_get(json,tokens,count,result,"addons");
    if (addons<0 || tokens[addons].type!=JSMN_ARRAY) {
        free(tokens); free(json); return 0;
    }
    i=addons+1;
    while (i<count && tokens[i].start<tokens[addons].end &&
           requests<24 && catalog->count<NEXUS_CATALOG_ITEMS) {
        if (tokens[i].type==JSMN_OBJECT) {
            int manifest=object_get(json,tokens,count,i,"manifest");
            int list=object_get(json,tokens,count,manifest,"catalogs");
            char transport[768]="";
            if (manifest>=0 && list>=0 && tokens[list].type==JSMN_ARRAY &&
                string_field(json,tokens,count,i,"transportUrl",transport,sizeof(transport))) {
                int j=list+1;
                while (j<count && tokens[j].start<tokens[list].end &&
                       requests<24 && catalog->count<NEXUS_CATALOG_ITEMS) {
                    if (tokens[j].type==JSMN_OBJECT) {
                        char type[32]="",id[96]="",name[96]="",route[1200];
                        int media_type=(category==NEXUS_CAT_POPULAR_MOVIES ||
                                        category==NEXUS_CAT_TOP_MOVIES) ?
                                       strcmp(type,"movie")==0 : 0;
                        string_field(json,tokens,count,j,"type",type,sizeof(type));
                        string_field(json,tokens,count,j,"id",id,sizeof(id));
                        string_field(json,tokens,count,j,"name",name,sizeof(name));
                        media_type=(strcmp(type,"movie")==0 || strcmp(type,"series")==0);
                        if (media_type && id[0] &&
                            make_catalog_url(transport,type,id,route,sizeof(route))) {
                            char *response=(char *)malloc(CATALOG_RESPONSE_CAP);
                            if (response) {
                                size_t response_size=0;
                                int status=0;
                                NexusCatalog parsed;
                                memset(&parsed,0,sizeof(parsed));
                                if (stremio_http_get(route,response,CATALOG_RESPONSE_CAP,
                                                     &response_size,&status) && response_size>0) {
                                    parse_metas(response,&parsed,type,0,0);
                                    for (int k=0;k<parsed.count &&
                                         catalog->count<NEXUS_CATALOG_ITEMS;k++) {
                                        if (media_category_match(&parsed.items[k],category,name,id) &&
                                            catalog_add(catalog,&parsed.items[k])) added++;
                                    }
                                }
                                free(response);
                            }
                            requests++;
                        }
                    }
                    j=token_next(tokens,count,j);
                }
            }
        }
        i=token_next(tokens,count,i);
    }
    free(tokens);
    free(json);
    return added;
}

void stremio_catalog_init(NexusCatalog catalogs[NEXUS_CATALOG_COUNT]) {
    static const char *names[NEXUS_CATALOG_COUNT] = {
        "ACAO", "AVENTURA", "ANIMACAO", "BIOGRAFIA", "COMEDIA",
        "CRIME", "DOCUMENTARIOS", "DRAMA", "FAMILIA", "FANTASIA",
        "HISTORIA", "TERROR", "MISTERIO", "ROMANCE", "FICCAO CIENTIFICA",
        "ESPORTES", "SUSPENSE", "GUERRA", "FAROESTE", "REALITY SHOWS",
        "TALK SHOWS", "GAME SHOWS", "LANCAMENTOS", "EM ALTA FILMES",
        "EM ALTA SERIES", "MELHORES SERIES", "MELHORES FILMES", "TV", "FUTEBOL"
    };
    int i;
    if (!catalogs) return;
    memset(catalogs, 0, sizeof(NexusCatalog) * NEXUS_CATALOG_COUNT);
    for (i = 0; i < NEXUS_CATALOG_COUNT; ++i)
        snprintf(catalogs[i].title, sizeof(catalogs[i].title), "%s", names[i]);
}

static int fetch_genre_catalog(NexusCatalog *catalog, const char *genre,
                               int movies, int series) {
    char extra[96];
    if (!catalog || !genre) return 0;
    snprintf(extra, sizeof(extra), "genre=%s", genre);
    if (movies) fetch_cinemeta(catalog, "movie", "top", extra);
    if (series) fetch_cinemeta(catalog, "series", "top", extra);
    return catalog->count;
}

int stremio_catalog_load_category(NexusCatalog catalogs[NEXUS_CATALOG_COUNT],
                                  int category, char *error, size_t error_cap) {
    NexusCatalog *catalog;
    int total = 0;
    if (!catalogs || category < 0 || category >= NEXUS_CATALOG_COUNT) {
        set_error(error, error_cap, "Catalogo invalido");
        return 0;
    }
    catalog = &catalogs[category];

    if (!stremio_network_init()) {
        set_error(error, error_cap, "Sem conexao com os servicos do Stremio");
        return 0;
    }

    if (category==NEXUS_CAT_TV) {
        fetch_account_catalogs(catalog,0);
        total=catalog->count;
    } else if (category==NEXUS_CAT_FOOTBALL) {
        fetch_account_catalogs(catalog,1);
        total=catalog->count;
    } else {
        total=fetch_addon_media_catalogs(catalog,category);
    }

    if (total == 0) {
        if (category == NEXUS_CAT_TV)
            set_error(error, error_cap, "Nenhum canal encontrado nos seus add-ons");
        else if (category == NEXUS_CAT_FOOTBALL)
            set_error(error, error_cap, "Nenhum catalogo de futebol encontrado nos seus add-ons");
        else
            set_error(error, error_cap, "Nenhum titulo recebido. Verifique a conexao e tente novamente.");
        return 0;
    }
    set_error(error, error_cap, "Catalogo atualizado com dados reais do Stremio");
    return total;
}


static int addon_has_resource(const char *json, const jsmntok_t *tokens, int count,
                              int manifest, const char *wanted) {
    int resources=object_get(json,tokens,count,manifest,"resources");
    if (resources<0 || tokens[resources].type!=JSMN_ARRAY) return 0;
    for (int i=resources+1;i<count && tokens[i].start<tokens[resources].end;
         i=token_next(tokens,count,i)) {
        if (tokens[i].type==JSMN_STRING && token_equals(json,&tokens[i],wanted))
            return 1;
        if (tokens[i].type==JSMN_OBJECT) {
            char name[48]="";
            if (string_field(json,tokens,count,i,"name",name,sizeof(name)) &&
                strcmp(name,wanted)==0) return 1;
            if (string_field(json,tokens,count,i,"id",name,sizeof(name)) &&
                strcmp(name,wanted)==0) return 1;
        }
    }
    return 0;
}

static int addon_supports_type(const char *json, const jsmntok_t *tokens, int count,
                               int manifest, const char *type) {
    int types=object_get(json,tokens,count,manifest,"types");
    if (types<0) return 1;
    if (tokens[types].type!=JSMN_ARRAY) return 0;
    for (int i=types+1;i<count && tokens[i].start<tokens[types].end;
         i=token_next(tokens,count,i)) {
        if (tokens[i].type==JSMN_STRING && token_equals(json,&tokens[i],type))
            return 1;
    }
    return 0;
}

static int make_stream_url(const char *transport, const char *type,
                           const char *id, char *out, size_t cap) {
    const char *manifest,*query;
    size_t base_len;
    int n;
    if (!transport || !type || !id || !out || cap==0) return 0;
    manifest=strstr(transport,"/manifest.json");
    if (!manifest) return 0;
    base_len=(size_t)(manifest-transport);
    query=strchr(manifest,'?');
    if (query)
        n=snprintf(out,cap,"%.*s/stream/%s/%s.json%s",
                   (int)base_len,transport,type,id,query);
    else
        n=snprintf(out,cap,"%.*s/stream/%s/%s.json",
                   (int)base_len,transport,type,id);
    return n>0 && (size_t)n<cap;
}

int stremio_catalog_resolve_stream(const NexusCatalogItem *item, char *url,
                                   size_t url_cap, char *error, size_t error_cap) {
    char *collection=NULL;
    jsmntok_t *tokens=NULL;
    int count,result,addons,requests=0;

    if (url && url_cap) url[0]='\0';
    if (!item || !item->id[0] || !item->type[0] || !url || url_cap<16) {
        set_error(error,error_cap,"Titulo invalido para buscar stream");
        return 0;
    }
    if (!stremio_network_init()) {
        set_error(error,error_cap,"Sem conexao para consultar os add-ons");
        return 0;
    }
    if (!read_addon_collection(&collection)) {
        set_error(error,error_cap,"Nao foi possivel ler os add-ons da conta");
        return 0;
    }
    tokens=(jsmntok_t *)malloc(sizeof(jsmntok_t)*16000);
    if (!tokens) {
        free(collection);
        set_error(error,error_cap,"Memoria insuficiente ao buscar stream");
        return 0;
    }
    count=parse_json(collection,tokens,16000);
    if (count<1) {
        free(tokens); free(collection);
        set_error(error,error_cap,"Lista de add-ons invalida");
        return 0;
    }
    result=root_result(collection,tokens,count);
    addons=object_get(collection,tokens,count,result,"addons");
    if (addons<0 || tokens[addons].type!=JSMN_ARRAY) {
        free(tokens); free(collection);
        set_error(error,error_cap,"A conta nao possui uma lista de add-ons valida");
        return 0;
    }

    for (int i=addons+1;i<count && tokens[i].start<tokens[addons].end && requests<48;
         i=token_next(tokens,count,i)) {
        if (tokens[i].type==JSMN_OBJECT) {
            int manifest=object_get(collection,tokens,count,i,"manifest");
            char transport[768]="";
            if (manifest>=0 &&
                addon_has_resource(collection,tokens,count,manifest,"stream") &&
                addon_supports_type(collection,tokens,count,manifest,item->type) &&
                string_field(collection,tokens,count,i,"transportUrl",
                             transport,sizeof(transport))) {
                char route[1200];
                if (make_stream_url(transport,item->type,item->id,route,sizeof(route))) {
                    char *response=(char *)malloc(CATALOG_RESPONSE_CAP);
                    if (response) {
                        size_t response_size=0;
                        int status=0;
                        requests++;
                        if (stremio_http_get(route,response,CATALOG_RESPONSE_CAP,
                                             &response_size,&status) && response_size>0) {
                            jsmntok_t *stream_tokens=(jsmntok_t *)malloc(sizeof(jsmntok_t)*12000);
                            if (stream_tokens) {
                                int stream_count=parse_json(response,stream_tokens,12000);
                                if (stream_count>0) {
                                    int stream_root=root_result(response,stream_tokens,stream_count);
                                    int streams=object_get(response,stream_tokens,stream_count,0,"streams");
                                    if (streams<0)
                                        streams=object_get(response,stream_tokens,stream_count,
                                                           stream_root,"streams");
                                    if (streams>=0 && stream_tokens[streams].type==JSMN_ARRAY) {
                                        for (int j=streams+1;j<stream_count &&
                                             stream_tokens[j].start<stream_tokens[streams].end;
                                             j=token_next(stream_tokens,stream_count,j)) {
                                            char candidate[1536]="";
                                            if (stream_tokens[j].type==JSMN_OBJECT &&
                                                string_field(response,stream_tokens,stream_count,j,
                                                             "url",candidate,sizeof(candidate)) &&
                                                (strncmp(candidate,"https://",8)==0 ||
                                                 strncmp(candidate,"http://",7)==0)) {
                                                snprintf(url,url_cap,"%s",candidate);
                                                free(stream_tokens);
                                                free(response);
                                                free(tokens);
                                                free(collection);
                                                set_error(error,error_cap,"Fonte direta encontrada");
                                                return 1;
                                            }
                                        }
                                    }
                                }
                                free(stream_tokens);
                            }
                        }
                        free(response);
                    }
                }
            }
        }
    }
    free(tokens);
    free(collection);
    set_error(error,error_cap,requests ?
              "Os add-ons nao retornaram uma URL direta de stream compativel" :
              "Nenhum add-on declara o recurso stream para este titulo");
    return 0;
}
