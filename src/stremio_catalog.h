#ifndef NEXUS_STREMIO_CATALOG_H
#define NEXUS_STREMIO_CATALOG_H

#include <stddef.h>

#define NEXUS_CATALOG_COUNT 29
#define NEXUS_CATALOG_ITEMS 48

enum {
    NEXUS_CAT_ACTION = 0,
    NEXUS_CAT_ADVENTURE,
    NEXUS_CAT_ANIMATION,
    NEXUS_CAT_BIOGRAPHY,
    NEXUS_CAT_COMEDY,
    NEXUS_CAT_CRIME,
    NEXUS_CAT_DOCUMENTARY,
    NEXUS_CAT_DRAMA,
    NEXUS_CAT_FAMILY,
    NEXUS_CAT_FANTASY,
    NEXUS_CAT_HISTORY,
    NEXUS_CAT_HORROR,
    NEXUS_CAT_MYSTERY,
    NEXUS_CAT_ROMANCE,
    NEXUS_CAT_SCI_FI,
    NEXUS_CAT_SPORT,
    NEXUS_CAT_THRILLER,
    NEXUS_CAT_WAR,
    NEXUS_CAT_WESTERN,
    NEXUS_CAT_REALITY_TV,
    NEXUS_CAT_TALK_SHOW,
    NEXUS_CAT_GAME_SHOW,
    NEXUS_CAT_RELEASES,
    NEXUS_CAT_POPULAR_MOVIES,
    NEXUS_CAT_POPULAR_SERIES,
    NEXUS_CAT_TOP_SERIES,
    NEXUS_CAT_TOP_MOVIES,
    NEXUS_CAT_TV,
    NEXUS_CAT_FOOTBALL
};

typedef struct NexusCatalogItem {
    char id[96];
    char type[24];
    char name[128];
    char poster[512];
    char background[512];
    char release_info[24];
    char rating[16];
    char genres[128];
    char description[240];
} NexusCatalogItem;

typedef struct NexusCatalog {
    char title[64];
    int count;
    NexusCatalogItem items[NEXUS_CATALOG_ITEMS];
} NexusCatalog;

void stremio_catalog_init(NexusCatalog catalogs[NEXUS_CATALOG_COUNT]);
int stremio_catalog_load_category(NexusCatalog catalogs[NEXUS_CATALOG_COUNT],
                                  int category, char *error, size_t error_cap);
int stremio_catalog_resolve_stream(const NexusCatalogItem *item, char *url,
                                   size_t url_cap, char *error, size_t error_cap);

#endif
