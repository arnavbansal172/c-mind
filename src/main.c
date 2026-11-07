/*
 * c-mind: Pure C99/C11 ultra-fast Markdown Mind-Map & Knowledge Graph Engine.
 * Zero external dependencies. Designed for high performance, low memory (<2MB),
 * and direct interoperability with AGY CLI and terminal workflows.
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAX_PATH_LEN    512
#define MAX_TITLE_LEN   256
#define MAX_NODES       1024
#define MAX_LINKS_PER_NODE 64
#define LINE_BUF_SIZE   4096

typedef struct {
    char target[MAX_TITLE_LEN];
} NoteLink;

typedef struct {
    char filename[MAX_PATH_LEN];
    char title[MAX_TITLE_LEN];
    NoteLink outgoing[MAX_LINKS_PER_NODE];
    size_t outgoing_count;
    size_t backlinks_count;
    size_t line_count;
    size_t word_count;
} NoteNode;

typedef struct {
    NoteNode nodes[MAX_NODES];
    size_t count;
} KnowledgeGraph;

/* Trim leading and trailing whitespace */
static char *trim_whitespace(char *str)
{
    while (isspace((unsigned char)*str)) {
        str++;
    }
    if (*str == 0) {
        return str;
    }
    char *end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) {
        end--;
    }
    end[1] = '\0';
    return str;
}

/* Strip file extension from filename */
static void extract_title_from_filename(const char *path, char *out, size_t max_len)
{
    const char *slash = strrchr(path, '/');
    const char *base = slash ? slash + 1 : path;
    size_t blen = strlen(base);
    if (blen >= max_len) {
        blen = max_len - 1;
    }
    memcpy(out, base, blen);
    out[blen] = '\0';
    char *dot = strrchr(out, '.');
    if (dot && strcmp(dot, ".md") == 0) {
        *dot = '\0';
    }
}

/* Parse a single Markdown file for mind-map outline */
static void render_markdown_tree(const char *filepath)
{
    FILE *f = fopen(filepath, "r");
    if (!f) {
        fprintf(stderr, "[-] Error opening file: %s\n", filepath);
        return;
    }

    printf("\033[1;36m┌── %s\033[0m\n", filepath);

    char line[LINE_BUF_SIZE];
    size_t line_num = 0;
    while (fgets(line, sizeof(line), f)) {
        line_num++;
        char *p = line;
        while (*p == ' ' || *p == '\t') {
            p++;
        }

        /* Check for Markdown headers */
        if (*p == '#') {
            int level = 0;
            while (*p == '#') {
                level++;
                p++;
            }
            if (*p == ' ') {
                p++;
                char *text = trim_whitespace(p);
                printf("\033[1;34m│\033[0m   ");
                for (int i = 1; i < level; i++) {
                    printf("  ");
                }
                const char *color = (level == 1) ? "\033[1;33m" : (level == 2) ? "\033[1;32m" : "\033[0;37m";
                printf("%s├─ [%zu] %s\033[0m\n", color, line_num, text);
            }
        }
        /* Check for bullet items */
        else if ((*p == '-' || *p == '*' || *p == '+') && *(p + 1) == ' ') {
            p += 2;
            char *text = trim_whitespace(p);
            /* Print top-level bullet points if short */
            if (strlen(text) > 0 && strlen(text) < 80) {
                printf("\033[1;34m│\033[0m       \033[0;90m• %s\033[0m\n", text);
            }
        }
    }

    printf("\033[1;36m└── [Total Lines: %zu]\033[0m\n\n", line_num);
    fclose(f);
}

/* Parse [[wikilinks]] inside markdown content */
static void extract_wikilinks(const char *content, NoteNode *node)
{
    const char *cur = content;
    while ((cur = strstr(cur, "[[")) != NULL) {
        cur += 2;
        const char *end = strstr(cur, "]]");
        if (!end) {
            break;
        }
        size_t len = (size_t)(end - cur);
        if (len > 0 && len < MAX_TITLE_LEN && node->outgoing_count < MAX_LINKS_PER_NODE) {
            char link[MAX_TITLE_LEN];
            memcpy(link, cur, len);
            link[len] = '\0';
            /* Strip alias if [[target|alias]] */
            char *pipe = strchr(link, '|');
            if (pipe) {
                *pipe = '\0';
            }
            char *trimmed = trim_whitespace(link);
            size_t tlen = strlen(trimmed);
            if (tlen > 0) {
                if (tlen >= MAX_TITLE_LEN) {
                    tlen = MAX_TITLE_LEN - 1;
                }
                memcpy(node->outgoing[node->outgoing_count].target, trimmed, tlen);
                node->outgoing[node->outgoing_count].target[tlen] = '\0';
                node->outgoing_count++;
            }
        }
        cur = end + 2;
    }
}

/* Scan directory for .md files and construct knowledge graph */
static void scan_notes_dir(const char *dir_path, KnowledgeGraph *kg)
{
    DIR *d = opendir(dir_path);
    if (!d) {
        return;
    }

    struct dirent *entry;
    while ((entry = readdir(d)) != NULL && kg->count < MAX_NODES) {
        if (entry->d_name[0] == '.') {
            continue;
        }
        char fullpath[MAX_PATH_LEN];
        snprintf(fullpath, sizeof(fullpath), "%s/%s", dir_path, entry->d_name);

        struct stat st;
        if (stat(fullpath, &st) == 0) {
            if (S_ISDIR(st.st_mode)) {
                scan_notes_dir(fullpath, kg);
            } else if (S_ISREG(st.st_mode)) {
                size_t nlen = strlen(entry->d_name);
                if (nlen > 3 && strcmp(entry->d_name + nlen - 3, ".md") == 0) {
                    NoteNode *node = &kg->nodes[kg->count];
                    memset(node, 0, sizeof(NoteNode));
                    size_t fplen = strlen(fullpath);
                    if (fplen >= MAX_PATH_LEN) {
                        fplen = MAX_PATH_LEN - 1;
                    }
                    memcpy(node->filename, fullpath, fplen);
                    node->filename[fplen] = '\0';
                    extract_title_from_filename(fullpath, node->title, MAX_TITLE_LEN);

                    FILE *f = fopen(fullpath, "r");
                    if (f) {
                        char line[LINE_BUF_SIZE];
                        while (fgets(line, sizeof(line), f)) {
                            node->line_count++;
                            extract_wikilinks(line, node);
                            char *tok = strtok(line, " \t\r\n");
                            while (tok) {
                                node->word_count++;
                                tok = strtok(NULL, " \t\r\n");
                            }
                        }
                        fclose(f);
                        kg->count++;
                    }
                }
            }
        }
    }
    closedir(d);

    /* Compute backlinks */
    for (size_t i = 0; i < kg->count; i++) {
        for (size_t j = 0; j < kg->count; j++) {
            if (i == j) continue;
            for (size_t l = 0; l < kg->nodes[j].outgoing_count; l++) {
                if (strcasecmp(kg->nodes[j].outgoing[l].target, kg->nodes[i].title) == 0) {
                    kg->nodes[i].backlinks_count++;
                    break;
                }
            }
        }
    }
}

/* Render terminal relationship graph */
static void render_knowledge_graph(const KnowledgeGraph *kg)
{
    printf("\033[1;35m═════════════════════════════════════════════════════════════════════\033[0m\n");
    printf("\033[1;37m  KNOWLEDGE GRAPH: %zu Notes Indexed\033[0m\n", kg->count);
    printf("\033[1;35m═════════════════════════════════════════════════════════════════════\033[0m\n\n");

    for (size_t i = 0; i < kg->count; i++) {
        const NoteNode *n = &kg->nodes[i];
        const char *hub_tag = (n->backlinks_count >= 3) ? " \033[1;33m[HUB]\033[0m" : "";
        printf("\033[1;32m● %s\033[0m%s \033[0;90m(%zu words, %zu in, %zu out)\033[0m\n",
               n->title, hub_tag, n->word_count, n->backlinks_count, n->outgoing_count);

        if (n->outgoing_count > 0) {
            for (size_t l = 0; l < n->outgoing_count; l++) {
                bool is_last = (l == n->outgoing_count - 1);
                printf("  %s─► \033[1;34m[[%s]]\033[0m\n", is_last ? "└" : "├", n->outgoing[l].target);
            }
        } else {
            printf("  \033[0;90m└─ (no outbound links)\033[0m\n");
        }
        printf("\n");
    }
}

/* Output JSON structure for AGY CLI integration */
static void output_json(const KnowledgeGraph *kg)
{
    printf("{\n  \"total_notes\": %zu,\n  \"notes\": [\n", kg->count);
    for (size_t i = 0; i < kg->count; i++) {
        const NoteNode *n = &kg->nodes[i];
        printf("    {\n");
        printf("      \"title\": \"%s\",\n", n->title);
        printf("      \"path\": \"%s\",\n", n->filename);
        printf("      \"lines\": %zu,\n", n->line_count);
        printf("      \"words\": %zu,\n", n->word_count);
        printf("      \"backlinks\": %zu,\n", n->backlinks_count);
        printf("      \"links\": [");
        for (size_t l = 0; l < n->outgoing_count; l++) {
            printf("\"%s\"%s", n->outgoing[l].target, (l + 1 < n->outgoing_count) ? ", " : "");
        }
        printf("]\n    }%s\n", (i + 1 < kg->count) ? "," : "");
    }
    printf("  ]\n}\n");
}

/* Search notes for keyword */
static void search_notes(const KnowledgeGraph *kg, const char *keyword)
{
    printf("[+] Searching for keyword '%s' across %zu notes...\n\n", keyword, kg->count);
    size_t matches = 0;

    for (size_t i = 0; i < kg->count; i++) {
        const NoteNode *n = &kg->nodes[i];
        FILE *f = fopen(n->filename, "r");
        if (!f) continue;

        char line[LINE_BUF_SIZE];
        size_t lnum = 0;
        bool file_matched = false;

        while (fgets(line, sizeof(line), f)) {
            lnum++;
            if (strcasestr(line, keyword)) {
                if (!file_matched) {
                    printf("\033[1;33m● %s\033[0m (\033[0;90m%s\033[0m)\n", n->title, n->filename);
                    file_matched = true;
                }
                char *clean = trim_whitespace(line);
                printf("  \033[0;36mline %zu:\033[0m %s\n", lnum, clean);
                matches++;
            }
        }
        fclose(f);
        if (file_matched) {
            printf("\n");
        }
    }
    printf("[+] Found %zu matching occurrences.\n", matches);
}

static KnowledgeGraph s_kg;

int main(int argc, char **argv)
{
    if (argc < 2) {
        printf("c-mind: Pure C Markdown Mind-Map & Knowledge Graph Engine\n");
        printf("Usage:\n");
        printf("  c-mind tree <file.md>         Render outline mind-map tree of markdown file\n");
        printf("  c-mind graph <dir>            Render terminal relationship graph of note vault\n");
        printf("  c-mind json <dir>             Output full graph in JSON for AGY CLI\n");
        printf("  c-mind search <dir> <keyword> Search keyword across all notes\n");
        return 0;
    }

    const char *cmd = argv[1];

    if (strcmp(cmd, "tree") == 0) {
        if (argc < 3) {
            fprintf(stderr, "[-] Specify a markdown file: c-mind tree <file.md>\n");
            return 1;
        }
        render_markdown_tree(argv[2]);
    } else if (strcmp(cmd, "graph") == 0) {
        const char *dir = (argc >= 3) ? argv[2] : ".";
        memset(&s_kg, 0, sizeof(s_kg));
        scan_notes_dir(dir, &s_kg);
        render_knowledge_graph(&s_kg);
    } else if (strcmp(cmd, "json") == 0) {
        const char *dir = (argc >= 3) ? argv[2] : ".";
        memset(&s_kg, 0, sizeof(s_kg));
        scan_notes_dir(dir, &s_kg);
        output_json(&s_kg);
    } else if (strcmp(cmd, "search") == 0) {
        if (argc < 4) {
            fprintf(stderr, "[-] Usage: c-mind search <dir> <keyword>\n");
            return 1;
        }
        const char *dir = argv[2];
        const char *keyword = argv[3];
        memset(&s_kg, 0, sizeof(s_kg));
        scan_notes_dir(dir, &s_kg);
        search_notes(&s_kg, keyword);
    } else {
        /* Default to tree if a file is passed directly */
        if (access(cmd, R_OK) == 0) {
            render_markdown_tree(cmd);
        } else {
            fprintf(stderr, "[-] Unknown command: %s (run without args for help)\n", cmd);
            return 1;
        }
    }

    return 0;
}
