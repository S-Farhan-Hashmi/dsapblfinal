#include "skiplist.h"

#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define SKIPLIST_MAX_LEVEL 16
#define PROMOTION_DENOMINATOR 4

typedef struct SkipNode {
    kv_record_t record;
    size_t level;
    struct SkipNode *forward[];
} SkipNode;

struct SkipList {
    SkipNode *head;
    size_t level;
    size_t count;
};

static SkipNode *node_create(size_t level, const kv_record_t *record) {
    if (level == 0 || level > SKIPLIST_MAX_LEVEL ||
        level > (SIZE_MAX - sizeof(SkipNode)) / sizeof(SkipNode *)) return NULL;
    SkipNode *node = malloc(sizeof(*node) + level * sizeof(node->forward[0]));
    if (!node) return NULL;
    node->record = *record;
    node->level = level;
    for (size_t i = 0; i < level; ++i) node->forward[i] = NULL;
    return node;
}

static size_t random_level(void) {
    size_t level = 1;
    while (level < SKIPLIST_MAX_LEVEL && rand() % PROMOTION_DENOMINATOR == 0) ++level;
    return level;
}

SkipList *skiplist_create(void) {
    SkipList *sl = calloc(1, sizeof(*sl));
    if (!sl) return NULL;
    kv_record_t empty = {0};
    sl->head = node_create(SKIPLIST_MAX_LEVEL, &empty);
    if (!sl->head) { free(sl); return NULL; }
    sl->level = 1;
    return sl;
}

void skiplist_clear(SkipList *sl) {
    if (!sl || !sl->head) return;
    SkipNode *node = sl->head->forward[0];
    while (node) { SkipNode *next = node->forward[0]; free(node); node = next; }
    for (size_t i = 0; i < SKIPLIST_MAX_LEVEL; ++i) sl->head->forward[i] = NULL;
    sl->level = 1;
    sl->count = 0;
}

void skiplist_destroy(SkipList *sl) {
    if (!sl) return;
    skiplist_clear(sl);
    free(sl->head);
    free(sl);
}

static bool valid_key(const char *key) { return key && key[0] && strlen(key) < KV_MAX_KEY_LEN; }

kv_status_t skiplist_upsert(SkipList *sl, const char *key, const char *value, bool is_tombstone) {
    if (!sl || !valid_key(key) || (!is_tombstone && (!value || strlen(value) >= KV_MAX_VALUE_LEN))) return KV_ERR_INVALID;
    SkipNode *update[SKIPLIST_MAX_LEVEL];
    SkipNode *current = sl->head;
    for (size_t i = sl->level; i-- > 0;) {
        while (current->forward[i] && kv_key_cmp(current->forward[i]->record.key, key) < 0) current = current->forward[i];
        update[i] = current;
    }
    current = current->forward[0];
    if (current && kv_key_cmp(current->record.key, key) == 0) {
        if (is_tombstone) current->record.value[0] = '\0';
        else memcpy(current->record.value, value, strlen(value) + 1);
        current->record.is_tombstone = is_tombstone;
        return KV_OK;
    }
    kv_record_t record = {0};
    memcpy(record.key, key, strlen(key) + 1);
    if (!is_tombstone) memcpy(record.value, value, strlen(value) + 1);
    record.is_tombstone = is_tombstone;
    size_t level = random_level();
    size_t old_level = sl->level;
    if (level > old_level)
        for (size_t i = old_level; i < level; ++i) update[i] = sl->head;
    SkipNode *node = node_create(level, &record);
    if (!node) return KV_ERR_NOMEM;
    for (size_t i = 0; i < level; ++i) { node->forward[i] = update[i]->forward[i]; update[i]->forward[i] = node; }
    if (level > old_level) sl->level = level;
    ++sl->count;
    return KV_OK;
}

bool skiplist_find(const SkipList *sl, const char *key, kv_record_t *out) {
    if (!sl || !valid_key(key) || !out) return false;
    SkipNode *current = sl->head;
    for (size_t i = sl->level; i-- > 0;)
        while (current->forward[i] && kv_key_cmp(current->forward[i]->record.key, key) < 0) current = current->forward[i];
    current = current->forward[0];
    if (!current || kv_key_cmp(current->record.key, key) != 0) return false;
    *out = current->record;
    return true;
}

size_t skiplist_count(const SkipList *sl) { return sl ? sl->count : 0; }

size_t skiplist_to_array(const SkipList *sl, kv_record_t *out, size_t cap) {
    if (!sl || (!out && cap != 0)) return 0;
    size_t copied = 0;
    for (SkipNode *node = sl->head->forward[0]; node && copied < cap; node = node->forward[0]) out[copied++] = node->record;
    return copied;
}

kv_status_t skiplist_show(const SkipList *sl, FILE *out) {
    if (!out) return KV_ERR_INVALID;
    if (!sl || sl->count == 0) {
        fputs("Skip List is empty.\n", out);
        return ferror(out) ? KV_ERR_IO : KV_OK;
    }

    fputs("Skip List:\n", out);
    for (size_t level = sl->level; level-- > 0;) {
        fprintf(out, "Level %zu: HEAD", level);
        for (SkipNode *node = sl->head->forward[level]; node; node = node->forward[level])
            fprintf(out, " -> %s", node->record.key);
        fputc('\n', out);
    }
    return ferror(out) ? KV_ERR_IO : KV_OK;
}
