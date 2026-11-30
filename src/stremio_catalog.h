#ifndef NEXUS_STREMIO_CATALOG_H
#define NEXUS_STREMIO_CATALOG_H

#include <stddef.h>

#define NEXUS_CATALOG_COUNT 7
#define NEXUS_CATALOG_ITEMS 24

enum {
    NEXUS_CAT_ACTION = 0,
    NEXUS_CAT_RELEASES,
    NEXUS_CAT_COMEDY,
    NEXUS_CAT_TV,
    NEXUS_CAT_FOOTBALL,
    NEXUS_CAT_TOP_SERIES,
    NEXUS_CAT_TOP_MOVIES
};

typedef struct NexusCatalogItem {
    char id[96];
    char type[24];
    char name[128];
    char poster[512];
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

int stremio_catalog_load_all(NexusCatalog catalogs[NEXUS_CATALOG_COUNT],
                             char *error, size_t error_cap);

#endif
