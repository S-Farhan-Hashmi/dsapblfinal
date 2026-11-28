#include "database.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define INPUT_SIZE 512
#define DEFAULT_CAPACITY 3

static void help(void) {
    puts("Commands: PUT <key> <value>, GET <key>, DELETE <key>, FLUSH, HELP, EXIT");
}

int main(void) {
    Database *db = NULL;
    kv_status_t status = database_open("./data", DEFAULT_CAPACITY, &db);
    if (status != KV_OK) { fprintf(stderr, "Could not open database (error %d).\n", status); return 1; }
    puts("========================================\n       MINI LSM KEY-VALUE DATABASE\n========================================");
    printf("Database directory: ./data\nMemTable capacity: %d\n", DEFAULT_CAPACITY);
    puts("Storage mode: test mock (in-memory only; flushes do not persist across runs).");
    puts("PUT reports when the operation succeeds; the database flushes automatically at capacity.");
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
            else { status = database_put(db, arg1, arg2); puts(status == KV_OK ? "Stored successfully (automatic flush runs at capacity)." : "PUT failed; pending MemTable data is retained if flushing failed."); }
        } else if (strcmp(command, "GET") == 0) {
            if (!arg1 || arg2) puts("Usage: GET <key>");
            else { char value[KV_MAX_VALUE_LEN]; kv_lookup_t result; status = database_get(db, arg1, value, &result);
                if (status != KV_OK) puts("GET failed."); else if (result == KV_FOUND) printf("Value: %s\n", value);
                else if (result == KV_DELETED) puts("Key not found (deleted)."); else puts("Key not found."); }
        } else if (strcmp(command, "DELETE") == 0) {
            if (!arg1 || arg2) puts("Usage: DELETE <key>");
            else { status = database_delete(db, arg1); puts(status == KV_OK ? "Key marked as deleted (automatic flush runs at capacity)." : "DELETE failed; pending MemTable data is retained if flushing failed."); }
        } else if (strcmp(command, "FLUSH") == 0) {
            if (arg1) puts("Usage: FLUSH"); else { status = database_flush(db); puts(status == KV_OK ? "MemTable flushed successfully." : "Flush failed."); }
        } else printf("Unknown command: %s\n", command);
    }
    database_close(db);
    puts("Database closed.");
    return 0;
}
