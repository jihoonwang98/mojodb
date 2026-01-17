#include "../include/repl.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char* argv[]) {
    const char* db_filename = "mojodb.db";

    // Check for custom database filename
    if (argc > 1) {
        db_filename = argv[1];
    }

    // Initialize REPL
    REPL* repl = NULL;
    Status status = repl_init(db_filename, &repl);
    if (status != STATUS_SUCCESS) {
        fprintf(stderr, "Failed to initialize REPL: error %d\n", status);
        return 1;
    }

    // Run REPL
    status = repl_run(repl);

    // Cleanup
    repl_free(repl);

    return (status == STATUS_SUCCESS) ? 0 : 1;
}
