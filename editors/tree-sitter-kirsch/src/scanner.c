// kirsch の tree-sitter 文法の外部スキャナ。
//
// ブロックコメント `/* ... */` は入れ子にできる（`/* a /* b */ c */` で 1 つ）。正規表現では
// 書けないので、ここで深さを数えて読む。

#include "tree_sitter/parser.h"

#include <stdbool.h>
#include <stdint.h>

enum TokenType {
    BLOCK_COMMENT,
};

void *tree_sitter_kirsch_external_scanner_create(void) { return NULL; }

void tree_sitter_kirsch_external_scanner_destroy(void *payload) { (void)payload; }

unsigned tree_sitter_kirsch_external_scanner_serialize(void *payload, char *buffer) {
    (void)payload;
    (void)buffer;
    return 0;
}

void tree_sitter_kirsch_external_scanner_deserialize(void *payload, const char *buffer,
                                                     unsigned length) {
    (void)payload;
    (void)buffer;
    (void)length;
}

static void advance(TSLexer *lexer) { lexer->advance(lexer, false); }

bool tree_sitter_kirsch_external_scanner_scan(void *payload, TSLexer *lexer,
                                              const bool *valid_symbols) {
    (void)payload;
    if (!valid_symbols[BLOCK_COMMENT]) {
        return false;
    }
    while (lexer->lookahead == ' ' || lexer->lookahead == '\t' || lexer->lookahead == '\n' ||
           lexer->lookahead == '\r') {
        lexer->advance(lexer, true);
    }
    if (lexer->lookahead != '/') {
        return false;
    }
    advance(lexer);
    if (lexer->lookahead != '*') {
        return false;
    }
    advance(lexer);
    uint32_t depth = 1;
    while (depth > 0) {
        if (lexer->eof(lexer)) {
            // 閉じていないコメントもファイルの終わりまでをコメントとする
            break;
        }
        if (lexer->lookahead == '/') {
            advance(lexer);
            if (lexer->lookahead == '*') {
                advance(lexer);
                ++depth;
            }
        } else if (lexer->lookahead == '*') {
            advance(lexer);
            if (lexer->lookahead == '/') {
                advance(lexer);
                --depth;
            }
        } else {
            advance(lexer);
        }
    }
    lexer->result_symbol = BLOCK_COMMENT;
    lexer->mark_end(lexer);
    return true;
}
