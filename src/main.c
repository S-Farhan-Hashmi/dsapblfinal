#include "database.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define INPUT_SIZE 512
#define DEFAULT_CAPACITY 10

static void help(void) {
    puts("Commands:");
    puts("  PUT <key> <value>");
    puts("  GET <key>");
    puts("  DELETE <key>");
    puts("  FLUSH");
    puts("  SHOW MEMTABLE");
    puts("  SHOW SKIPLIST");
    puts("  SHOW SSTABLES");
    puts("  HELP");
    puts("  EXIT");
    puts("  QUIT (alias for EXIT)");
}

static void report_show_status(kv_status_t status) {
    if (status != KV_OK) fprintf(stderr, "Could not display information (error %d).\n", status);
}

int main(void) {
    Database *db = NULL;
    kv_status_t status = database_open("./data", DEFAULT_CAPACITY, &db);
    if (status != KV_OK) { fprintf(stderr, "Could not open database (error %d).\n", status); return 1; }
    puts("========================================\n       MINI LSM KEY-VALUE DATABASE\n========================================");
    printf("Database directory: ./data\nMemTable capacity: %d\n", DEFAULT_CAPACITY);
    puts("Storage mode: real SSTable storage.");
    help();
    char line[INPUT_SIZE];
    while (printf("\ndb> "), fflush(stdout), fgets(line, sizeof(line), stdin)) {
        size_t len = strlen(line);
        if (len && line[len - 1] == '\n') line[--len] = '\0';
        else if (!feof(stdin)) { int ch; while ((ch = getchar()) != '\n' && ch != EOF) {} puts("Input too long."); continue; }
        char *command = strtok(line, " \t\r");
        if (!command) continue;
        for (char *p = command; *p; ++p) *p = (char)toupper((unsigned char)*p);
        char *arg1 = strtok(NULL, " \t\r");
        char *arg2 = strtok(NULL, " \t\r");
        char *extra = strtok(NULL, " \t\r");
        if (strcmp(command, "EXIT") == 0 || strcmp(command, "QUIT") == 0) {
            if (arg1) puts("Usage: EXIT"); else break;
        } else if (strcmp(command, "HELP") == 0) {
            if (arg1) puts("Usage: HELP"); else help();
        } else if (strcmp(command, "PUT") == 0) {
            if (!arg1 || !arg2 || extra) puts("Usage: PUT <key> <value>");
            else {
                size_t records_before = database_memtable_count(db);
                status = database_put(db, arg1, arg2);
                if (status != KV_OK) {
                    fprintf(stderr, "PUT failed (error %d); pending data is retained if flushing failed.\n", status);
                } else {
                    puts("Stored successfully.");
                    if (records_before > 0 && database_memtable_count(db) == 0)
                        puts("MemTable full — flushed to storage.");
                }
            }
        } else if (strcmp(command, "GET") == 0) {
            if (!arg1 || arg2) puts("Usage: GET <key>");
            else { char value[KV_MAX_VALUE_LEN]; kv_lookup_t result; status = database_get(db, arg1, value, &result);
                if (status != KV_OK) puts("GET failed."); else if (result == KV_FOUND) printf("Value: %s\n", value);
                else if (result == KV_DELETED) puts("Key not found (deleted)."); else puts("Key not found."); }
        } else if (strcmp(command, "DELETE") == 0) {
            if (!arg1 || arg2) puts("Usage: DELETE <key>");
            else {
                status = database_delete(db, arg1);
                if (status == KV_OK) puts("Key marked as deleted.");
                else fprintf(stderr, "DELETE failed (error %d); pending data is retained if flushing failed.\n", status);
            }
        } else if (strcmp(command, "FLUSH") == 0) {
            if (arg1) puts("Usage: FLUSH"); else { status = database_flush(db); puts(status == KV_OK ? "MemTable flushed successfully." : "Flush failed."); }
        } else if (strcmp(command, "SHOW") == 0) {
            if (arg2 || !arg1) {
                puts("Usage: SHOW MEMTABLE | SHOW SKIPLIST | SHOW SSTABLES");
            } else {
                for (char *p = arg1; *p; ++p) *p = (char)toupper((unsigned char)*p);
                if (strcmp(arg1, "MEMTABLE") == 0) report_show_status(database_show_memtable(db, stdout));
                else if (strcmp(arg1, "SKIPLIST") == 0) report_show_status(database_show_skiplist(db, stdout));
                else if (strcmp(arg1, "SSTABLES") == 0) report_show_status(database_show_sstables(db, stdout));
                else puts("Unsupported SHOW target. Valid targets: MEMTABLE, SKIPLIST, SSTABLES.");
            }
        } else {
            printf("Unknown command: %s. Type HELP for available commands.\n", command);
        }
    }
    database_close(db);
    puts("Database closed.");
    return 0;
}
