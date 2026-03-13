#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>

#define MAX_VARS 100
#define MAX_LINE_LEN 512

/* =========================================
   1. SYMBOL TRACKING MODULE
   ========================================= */

typedef struct {
    char name[64];
    bool initialized;
    bool used;
    int declared_line;
} Variable;

Variable sym_table[MAX_VARS];
int sym_count = 0;

// Helper function to check if a word exists as a standalone token
bool contains_word(const char *line, const char *word) {
    const char *p = line;
    int len = strlen(word);
    while ((p = strstr(p, word)) != NULL) {
        // Check boundaries to ensure it's not a substring of another word (e.g., 'x' inside 'max')
        bool left_ok = (p == line || (!isalnum((unsigned char)*(p - 1)) && *(p - 1) != '_'));
        bool right_ok = (!isalnum((unsigned char)*(p + len)) && *(p + len) != '_');
        if (left_ok && right_ok) return true;
        p += 1;
    }
    return false;
}

/* =========================================
   2. LEXICAL & PARSING HEURISTICS MODULE
   ========================================= */

void parse_declarations(const char *line, int line_num) {
    const char *types[] = {"int ", "float ", "char ", "double ", "long ", "short ", NULL};
    
    for (int i = 0; types[i] != NULL; i++) {
        const char *p = strstr(line, types[i]);
        if (p != NULL) {
            p += strlen(types[i]);
            while (*p == ' ') p++; // Skip spaces
            
            char var_name[64];
            int j = 0;
            // Extract the variable name
            while (isalnum((unsigned char)*p) || *p == '_') {
                var_name[j++] = *p++;
            }
            var_name[j] = '\0';

            if (j > 0 && sym_count < MAX_VARS) {
                strcpy(sym_table[sym_count].name, var_name);
                sym_table[sym_count].declared_line = line_num;
                sym_table[sym_count].used = false;
                
                // If there's an '=' on the same line, consider it initialized
                sym_table[sym_count].initialized = (strchr(p, '=') != NULL);
                sym_count++;
            }
        }
    }
}

/* =========================================
   3. RULE-BASED LINT CHECKS MODULE
   ========================================= */

void check_variable_usage(const char *line, int line_num) {
    for (int i = 0; i < sym_count; i++) {
        if (contains_word(line, sym_table[i].name)) {
            if (line_num == sym_table[i].declared_line) continue;

            sym_table[i].used = true;

            // Simple check: if not initialized previously and used without an assignment on this line
            if (!sym_table[i].initialized) {
                if (strchr(line, '=') != NULL) {
                    sym_table[i].initialized = true;
                } else {
                    printf("Warning (Line %d): Variable '%s' used before initialization.\n", line_num, sym_table[i].name);
                    sym_table[i].initialized = true; // Prevent duplicate warnings
                }
            }
        }
    }
}

void check_conditionals(const char *line, int line_num) {
    const char *if_ptr = strstr(line, "if");
    if (if_ptr != NULL && (if_ptr == line || !isalnum((unsigned char)*(if_ptr-1)))) {
        const char *open_paren = strchr(if_ptr, '(');
        if (open_paren) {
            const char *close_paren = strrchr(open_paren, ')');
            if (close_paren) {
                int len = close_paren - open_paren - 1;
                char cond[256] = {0};
                strncpy(cond, open_paren + 1, len);
                
                // 1. Check for suspicious assignments (single '=' but no relational operators)
                int eq_count = 0;
                bool has_relational = false;
                for (int i = 0; i < len; i++) {
                    if (cond[i] == '=') {
                        if (i > 0 && (cond[i-1] == '<' || cond[i-1] == '>' || cond[i-1] == '!' || cond[i-1] == '=')) {
                            has_relational = true;
                        } else if (i < len - 1 && cond[i+1] == '=') {
                            has_relational = true;
                            i++; // Skip next '='
                        } else {
                            eq_count++;
                        }
                    }
                }
                if (eq_count > 0 && !has_relational) {
                    printf("Warning (Line %d): Suspicious assignment inside conditional statement.\n", line_num);
                }

                // 2. Check for constant conditions
                char *c = cond;
                while (*c == ' ') c++; // trim left
                char *end = c + strlen(c) - 1;
                while (end > c && *end == ' ') { *end = '\0'; end--; } // trim right

                if (strcmp(c, "1") == 0 || strcmp(c, "0") == 0 || strcmp(c, "true") == 0 || strcmp(c, "false") == 0) {
                    printf("Warning (Line %d): Constant condition in control statement.\n", line_num);
                }
            }
        }
    }
}

/* =========================================
   4. FILE PROCESSING & MAIN DRIVER
   ========================================= */

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: %s <source_file.c>\n", argv[0]);
        return 1;
    }

    FILE *file = fopen(argv[1], "r");
    if (!file) {
        perror("Error opening file");
        return 1;
    }

    char line[MAX_LINE_LEN];
    int line_num = 0;
    bool after_return = false;

    printf("--- Starting Static Analysis on %s ---\n", argv[1]);

    while (fgets(line, sizeof(line), file)) {
        line_num++;

        // Rule: Unreachable code after return
        if (after_return) {
            bool has_code = false;
            for(int i = 0; line[i] != '\0'; i++) {
                if (!isspace((unsigned char)line[i]) && line[i] != '}') {
                    has_code = true;
                    break;
                }
            }
            if (has_code) {
                printf("Warning (Line %d): Unreachable code after a return statement.\n", line_num);
                after_return = false; 
            }
            if (strchr(line, '}') != NULL) {
                after_return = false; // Reset if block closes
            }
        }

        if (strstr(line, "return") != NULL) {
            after_return = true;
        }

        // Run Analysis Modules
        parse_declarations(line, line_num);
        check_variable_usage(line, line_num);
        check_conditionals(line, line_num);
    }

    fclose(file);

    // Final Rule Check: Variables declared but never used
    for (int i = 0; i < sym_count; i++) {
        if (!sym_table[i].used) {
            printf("Warning (Line %d): Variable '%s' declared but never used.\n", 
                   sym_table[i].declared_line, sym_table[i].name);
        }
    }

    printf("--- Analysis Complete ---\n");
    return 0;
}