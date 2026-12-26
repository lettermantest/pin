// Pin (📌) v0.1 compiler — single-file C99 transpiler
#define _POSIX_C_SOURCE 200809L
#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

typedef enum {
    TK_EOF, TK_ID, TK_NUM, TK_STR, TK_CHR,
    TK_LBRACE, TK_RBRACE, TK_LPAREN, TK_RPAREN, TK_LBRACK, TK_RBRACK,
    TK_COLON, TK_COMMA, TK_DOT, TK_DOTDOT, TK_ARROW, TK_EQ, TK_Q, TK_BANG,
    TK_TILDE, TK_CARET, TK_STAR, TK_OP
} TokKind;

typedef struct {
    TokKind kind;
    const char *text;
    size_t len;
    int line, col;
} Tok;

typedef struct {
    Tok *data;
    size_t len, cap;
} TokVec;

typedef struct {
    char *data;
    size_t len, cap;
} StrBuf;

typedef struct {
    TokVec toks;
    size_t pos;
    StrBuf out;
    int indent;
    bool has_void_main;
} Parser;

static void die(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "pin: ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
    exit(1);
}

static void tok_err(Tok t, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "pin:%d:%d: ", t.line, t.col);
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
    exit(1);
}

static void sb_reserve(StrBuf *b, size_t need) {
    if (b->len + need + 1 <= b->cap) return;
    size_t ncap = b->cap ? b->cap * 2 : 1024;
    while (ncap < b->len + need + 1) ncap *= 2;
    b->data = realloc(b->data, ncap);
    if (!b->data) die("out of memory");
    b->cap = ncap;
}

static void sb_putn(StrBuf *b, const char *s, size_t n) {
    sb_reserve(b, n);
    memcpy(b->data + b->len, s, n);
    b->len += n;
    b->data[b->len] = '\0';
}

static void sb_puts(StrBuf *b, const char *s) { sb_putn(b, s, strlen(s)); }
static void sb_putc(StrBuf *b, char c) { sb_putn(b, &c, 1); }

static void sb_indent(StrBuf *b, int level) {
    for (int i = 0; i < level; i++) sb_puts(b, "  ");
}

static void tv_push(TokVec *v, Tok t) {
    if (v->len == v->cap) {
        v->cap = v->cap ? v->cap * 2 : 256;
        v->data = realloc(v->data, v->cap * sizeof(Tok));
        if (!v->data) die("out of memory");
    }
    v->data[v->len++] = t;
}

static bool is_id_start(unsigned char c) { return isalpha(c) || c == '_'; }
static bool is_id_cont(unsigned char c) { return isalnum(c) || c == '_'; }

static TokVec lex(const char *src) {
    TokVec v = {0};
    int line = 1, col = 1;
    const char *p = src;
    while (*p) {
        if (*p == ' ' || *p == '\t' || *p == '\r' || *p == ';') {
            p++; col++; continue;
        }
        if (*p == '\n') { p++; line++; col = 1; continue; }
        if (*p == '/' && p[1] == '/') {
            while (*p && *p != '\n') { p++; col++; }
            continue;
        }
        int sl = line, sc = col;
        const char *st = p;
        if (is_id_start((unsigned char)*p)) {
            while (is_id_cont((unsigned char)*p)) { p++; col++; }
            tv_push(&v, (Tok){TK_ID, st, (size_t)(p - st), sl, sc});
            continue;
        }
        if (isdigit((unsigned char)*p)) {
            while (isalnum((unsigned char)*p) || *p == '_') { p++; col++; }
            if (*p == '.' && p[1] != '.' && isdigit((unsigned char)p[1])) {
                p++; col++;
                while (isalnum((unsigned char)*p) || *p == '_') { p++; col++; }
            }
            tv_push(&v, (Tok){TK_NUM, st, (size_t)(p - st), sl, sc});
            continue;
        }
        if (*p == '"' || *p == '\'') {
            char q = *p++; col++;
            while (*p && *p != q) {
                if (*p == '\\' && p[1]) { p += 2; col += 2; }
                else { if (*p == '\n') { line++; col = 1; } else col++; p++; }
            }
            if (!*p) tok_err((Tok){TK_EOF, st, 1, sl, sc}, "unterminated literal");
            p++; col++;
            tv_push(&v, (Tok){q == '"' ? TK_STR : TK_CHR, st, (size_t)(p - st), sl, sc});
            continue;
        }
        // Multi-char operators
        if (*p == '.' && p[1] == '.' && p[2] == '.') {
            p += 3; col += 3; tv_push(&v, (Tok){TK_OP, st, 3, sl, sc}); continue;
        }
        if (*p == '.' && p[1] == '.') {
            p += 2; col += 2; tv_push(&v, (Tok){TK_DOTDOT, st, 2, sl, sc}); continue;
        }
        if (*p == '-' && p[1] == '>') {
            p += 2; col += 2; tv_push(&v, (Tok){TK_ARROW, st, 2, sl, sc}); continue;
        }
        if ((p[0] == '=' && p[1] == '=') || (p[0] == '!' && p[1] == '=') ||
            (p[0] == '<' && p[1] == '=') || (p[0] == '>' && p[1] == '=') ||
            (p[0] == '&' && p[1] == '&') || (p[0] == '|' && p[1] == '|') ||
            (p[0] == '<' && p[1] == '<') || (p[0] == '>' && p[1] == '>') ||
            (p[0] == '+' && p[1] == '=') || (p[0] == '-' && p[1] == '=') ||
            (p[0] == '*' && p[1] == '=') || (p[0] == '/' && p[1] == '=')) {
            p += 2; col += 2; tv_push(&v, (Tok){TK_OP, st, 2, sl, sc}); continue;
        }
        TokKind k = TK_OP;
        switch (*p) {
            case '{': k = TK_LBRACE; break;
            case '}': k = TK_RBRACE; break;
            case '(': k = TK_LPAREN; break;
            case ')': k = TK_RPAREN; break;
            case '[': k = TK_LBRACK; break;
            case ']': k = TK_RBRACK; break;
            case ':': k = TK_COLON; break;
            case ',': k = TK_COMMA; break;
            case '.': k = TK_DOT; break;
            case '=': k = TK_EQ; break;
            case '?': k = TK_Q; break;
            case '!': k = TK_BANG; break;
            case '~': k = TK_TILDE; break;
            case '^': k = TK_CARET; break;
            case '*': k = TK_STAR; break;
            default: k = TK_OP; break;
        }
        p++; col++;
        tv_push(&v, (Tok){k, st, 1, sl, sc});
    }
    tv_push(&v, (Tok){TK_EOF, p, 0, line, col});
    return v;
}

static Tok peek(Parser *pr) { return pr->toks.data[pr->pos]; }
static Tok peek_at(Parser *pr, size_t off) {
    size_t i = pr->pos + off;
    return i < pr->toks.len ? pr->toks.data[i] : pr->toks.data[pr->toks.len - 1];
}
static Tok next(Parser *pr) { return pr->toks.data[pr->pos++]; }
static bool tok_is(Tok t, const char *s) {
    return t.kind == TK_ID && strlen(s) == t.len && strncmp(t.text, s, t.len) == 0;
}
static Tok expect(Parser *pr, TokKind k, const char *what) {
    Tok t = next(pr);
    if (t.kind != k) tok_err(t, "expected %s", what);
    return t;
}

static const char *map_scalar_type(Tok t) {
    if (tok_is(t, "i8"))  return "int8_t";
    if (tok_is(t, "i32")) return "int32_t";
    if (tok_is(t, "i64")) return "int64_t";
    if (tok_is(t, "u8"))  return "uint8_t";
    if (tok_is(t, "u32")) return "uint32_t";
    if (tok_is(t, "u64")) return "uint64_t";
    if (tok_is(t, "f32")) return "float";
    if (tok_is(t, "f64")) return "double";
    if (tok_is(t, "b"))   return "bool";
    if (tok_is(t, "s"))   return "const char*";
    if (tok_is(t, "v"))   return "void";
    return NULL;
}

// Parses type + optional array suffix, emitting C declarator with `name`.
static void emit_decl(Parser *pr, const char *name, size_t name_len) {
    int ptrs = 0;
    while (peek(pr).kind == TK_STAR) { next(pr); ptrs++; }
    Tok base = expect(pr, TK_ID, "type name");
    const char *mapped = map_scalar_type(base);
    if (mapped) sb_puts(&pr->out, mapped);
    else sb_putn(&pr->out, base.text, base.len);
    for (int i = 0; i < ptrs; i++) sb_putc(&pr->out, '*');
    if (name && name_len) {
        sb_putc(&pr->out, ' ');
        sb_putn(&pr->out, name, name_len);
    }
    while (peek(pr).kind == TK_LBRACK) {
        next(pr);
        sb_putc(&pr->out, '[');
        while (peek(pr).kind != TK_RBRACK && peek(pr).kind != TK_EOF) {
            Tok t = next(pr);
            sb_putn(&pr->out, t.text, t.len);
        }
        expect(pr, TK_RBRACK, "]");
        sb_putc(&pr->out, ']');
    }
}

// Emit tokens of a single expression until delimiter or new statement line.
static void emit_expr_until(Parser *pr, bool stop_on_lbrace, bool stop_on_dotdot, bool stop_on_newline_stmt) {
    int paren = 0, brack = 0, brace = 0;
    bool first = true;
    int last_line = peek(pr).line;
    TokKind prev_kind = TK_EOF;
    while (peek(pr).kind != TK_EOF) {
        Tok t = peek(pr);
        if (paren == 0 && brack == 0 && brace == 0) {
            if (stop_on_lbrace && t.kind == TK_LBRACE) break;
            if (stop_on_dotdot && t.kind == TK_DOTDOT) break;
            if (!first && stop_on_newline_stmt && t.line != last_line) {
                bool cont = (prev_kind == TK_OP || prev_kind == TK_EQ || prev_kind == TK_COMMA ||
                             prev_kind == TK_DOT || prev_kind == TK_ARROW ||
                             t.kind == TK_OP || t.kind == TK_DOT || t.kind == TK_ARROW);
                if (!cont) break;
            }
            if (!first && (t.kind == TK_RBRACE ||
                           (t.line != last_line && (t.kind == TK_BANG ||
                            t.kind == TK_Q || t.kind == TK_TILDE || t.kind == TK_CARET))))
                break;
            if (t.kind == TK_RPAREN || t.kind == TK_RBRACK || t.kind == TK_COMMA)
                break;
        }
        next(pr);
        if (t.kind == TK_LPAREN) paren++;
        else if (t.kind == TK_RPAREN) paren--;
        else if (t.kind == TK_LBRACK) brack++;
        else if (t.kind == TK_RBRACK) brack--;
        else if (t.kind == TK_LBRACE) brace++;
        else if (t.kind == TK_RBRACE) brace--;

        // Spaces between adjacent identifiers/numbers/ops for valid C99
        if (!first && t.kind != TK_COMMA && t.kind != TK_RPAREN && t.kind != TK_RBRACK &&
            t.kind != TK_LPAREN && t.kind != TK_LBRACK && t.kind != TK_DOT && t.kind != TK_ARROW &&
            prev_kind != TK_LPAREN && prev_kind != TK_LBRACK && prev_kind != TK_DOT && prev_kind != TK_ARROW) {
            sb_putc(&pr->out, ' ');
        }
        sb_putn(&pr->out, t.text, t.len);
        first = false;
        last_line = t.line;
        prev_kind = t.kind;
    }
    if (first) tok_err(peek(pr), "expected expression");
}

static void emit_stmt(Parser *pr);

static void emit_block(Parser *pr) {
    expect(pr, TK_LBRACE, "{");
    sb_puts(&pr->out, "{\n");
    pr->indent++;
    while (peek(pr).kind != TK_RBRACE && peek(pr).kind != TK_EOF) {
        emit_stmt(pr);
    }
    expect(pr, TK_RBRACE, "}");
    pr->indent--;
    sb_indent(&pr->out, pr->indent);
    sb_puts(&pr->out, "}");
}

static void emit_stmt(Parser *pr) {
    Tok t = peek(pr);
    sb_indent(&pr->out, pr->indent);
    if (tok_is(t, "v")) {
        next(pr);
        Tok name = expect(pr, TK_ID, "variable name");
        expect(pr, TK_COLON, ":");
        emit_decl(pr, name.text, name.len);
        if (peek(pr).kind == TK_EQ) {
            next(pr);
            sb_puts(&pr->out, " = ");
            emit_expr_until(pr, false, false, true);
        } else {
            sb_puts(&pr->out, " = {0}");
        }
        sb_puts(&pr->out, ";\n");
        return;
    }
    if (t.kind == TK_Q) {
        next(pr);
        sb_puts(&pr->out, "if (");
        emit_expr_until(pr, true, false, false);
        sb_puts(&pr->out, ") ");
        emit_block(pr);
        while (peek(pr).kind == TK_BANG) {
            next(pr);
            if (peek(pr).kind == TK_Q) {
                next(pr);
                sb_puts(&pr->out, " else if (");
                emit_expr_until(pr, true, false, false);
                sb_puts(&pr->out, ") ");
                emit_block(pr);
            } else {
                sb_puts(&pr->out, " else ");
                emit_block(pr);
                break;
            }
        }
        sb_putc(&pr->out, '\n');
        return;
    }
    if (t.kind == TK_TILDE) {
        next(pr);
        // Range for: ~ i: type = start..end { ... }
        if (peek(pr).kind == TK_ID && peek_at(pr, 1).kind == TK_COLON) {
            Tok ivar = next(pr);
            next(pr); // ':'
            sb_puts(&pr->out, "for (");
            emit_decl(pr, ivar.text, ivar.len);
            expect(pr, TK_EQ, "=");
            sb_puts(&pr->out, " = ");
            emit_expr_until(pr, false, true, false);
            expect(pr, TK_DOTDOT, "..");
            sb_puts(&pr->out, "; ");
            sb_putn(&pr->out, ivar.text, ivar.len);
            sb_puts(&pr->out, " < ");
            emit_expr_until(pr, true, false, false);
            sb_puts(&pr->out, "; ");
            sb_putn(&pr->out, ivar.text, ivar.len);
            sb_puts(&pr->out, "++) ");
            emit_block(pr);
            sb_putc(&pr->out, '\n');
            return;
        }
        sb_puts(&pr->out, "while (");
        emit_expr_until(pr, true, false, false);
        sb_puts(&pr->out, ") ");
        emit_block(pr);
        sb_putc(&pr->out, '\n');
        return;
    }
    if (t.kind == TK_CARET) {
        Tok caret = next(pr);
        Tok nxt = peek(pr);
        if (nxt.kind == TK_RBRACE || nxt.kind == TK_EOF || nxt.line != caret.line) {
            sb_puts(&pr->out, "return;\n");
        } else {
            sb_puts(&pr->out, "return ");
            emit_expr_until(pr, false, false, true);
            sb_puts(&pr->out, ";\n");
        }
        return;
    }
    if (tok_is(t, "brk")) { next(pr); sb_puts(&pr->out, "break;\n"); return; }
    if (tok_is(t, "nxt")) { next(pr); sb_puts(&pr->out, "continue;\n"); return; }
    if (t.kind == TK_LBRACE) { emit_block(pr); sb_putc(&pr->out, '\n'); return; }
    // Expression statement or assignment
    emit_expr_until(pr, false, false, true);
    sb_puts(&pr->out, ";\n");
}

static void emit_params(Parser *pr) {
    expect(pr, TK_LPAREN, "(");
    sb_putc(&pr->out, '(');
    bool first = true;
    while (peek(pr).kind != TK_RPAREN && peek(pr).kind != TK_EOF) {
        if (!first) sb_puts(&pr->out, ", ");
        Tok p = peek(pr);
        if (p.kind == TK_OP && p.len == 3 && strncmp(p.text, "...", 3) == 0) {
            next(pr);
            sb_puts(&pr->out, "...");
            first = false;
            if (peek(pr).kind == TK_COMMA) next(pr);
            continue;
        }
        Tok pname = expect(pr, TK_ID, "parameter name");
        expect(pr, TK_COLON, ":");
        emit_decl(pr, pname.text, pname.len);
        first = false;
        if (peek(pr).kind == TK_COMMA) next(pr);
    }
    expect(pr, TK_RPAREN, ")");
    sb_putc(&pr->out, ')');
}

static void emit_top(Parser *pr) {
    Tok t = next(pr);
    if (tok_is(t, "I")) {
        Tok nxt = peek(pr);
        sb_puts(&pr->out, "#include ");
        if (nxt.kind == TK_STR) {
            next(pr);
            sb_putn(&pr->out, nxt.text, nxt.len);
        } else if (nxt.kind == TK_OP && nxt.len == 1 && nxt.text[0] == '<') {
            next(pr);
            sb_putc(&pr->out, '<');
            while (peek(pr).kind != TK_EOF &&
                   !(peek(pr).kind == TK_OP && peek(pr).len == 1 && peek(pr).text[0] == '>')) {
                Tok k = next(pr);
                sb_putn(&pr->out, k.text, k.len);
            }
            if (peek(pr).kind == TK_EOF) tok_err(nxt, "unterminated <include>");
            next(pr);
            sb_putc(&pr->out, '>');
        } else {
            tok_err(nxt, "expected \"header.h\" or <header.h> after I");
        }
        sb_putc(&pr->out, '\n');
        return;
    }
    if (tok_is(t, "T")) {
        Tok name = expect(pr, TK_ID, "struct name");
        expect(pr, TK_LBRACE, "{");
        sb_puts(&pr->out, "typedef struct { ");
        while (peek(pr).kind != TK_RBRACE && peek(pr).kind != TK_EOF) {
            Tok fname = expect(pr, TK_ID, "field name");
            expect(pr, TK_COLON, ":");
            emit_decl(pr, fname.text, fname.len);
            sb_puts(&pr->out, "; ");
            if (peek(pr).kind == TK_COMMA) next(pr);
        }
        expect(pr, TK_RBRACE, "}");
        sb_puts(&pr->out, "} ");
        sb_putn(&pr->out, name.text, name.len);
        sb_puts(&pr->out, ";\n\n");
        return;
    }
    if (tok_is(t, "C")) {
        Tok name = expect(pr, TK_ID, "const name");
        expect(pr, TK_COLON, ":");
        sb_puts(&pr->out, "static const ");
        emit_decl(pr, name.text, name.len);
        expect(pr, TK_EQ, "=");
        sb_puts(&pr->out, " = ");
        emit_expr_until(pr, false, false, true);
        sb_puts(&pr->out, ";\n\n");
        return;
    }
    if (tok_is(t, "E") || tok_is(t, "F")) {
        bool is_ext = tok_is(t, "E");
        Tok name = expect(pr, TK_ID, "function name");
        bool is_main = (!is_ext && tok_is(name, "main"));
        // Buffer params + return type so we can emit C signature in order.
        size_t params_start = pr->pos;
        expect(pr, TK_LPAREN, "(");
        int depth = 1;
        while (depth > 0 && peek(pr).kind != TK_EOF) {
            Tok k = next(pr);
            if (k.kind == TK_LPAREN) depth++;
            else if (k.kind == TK_RPAREN) depth--;
        }
        if (peek(pr).kind == TK_ARROW) {
            next(pr);
            emit_decl(pr, NULL, 0);
        } else {
            if (is_main) {
                sb_puts(&pr->out, "int");
                pr->has_void_main = true;
            } else {
                sb_puts(&pr->out, "void");
            }
        }
        sb_putc(&pr->out, ' ');
        sb_putn(&pr->out, name.text, name.len);
        size_t after_ret = pr->pos;
        pr->pos = params_start;
        emit_params(pr);
        pr->pos = after_ret;
        if (is_ext) {
            sb_puts(&pr->out, ";\n");
            return;
        }
        sb_putc(&pr->out, ' ');
        if (is_main && pr->has_void_main) {
            expect(pr, TK_LBRACE, "{");
            sb_puts(&pr->out, "{\n");
            pr->indent++;
            while (peek(pr).kind != TK_RBRACE && peek(pr).kind != TK_EOF)
                emit_stmt(pr);
            expect(pr, TK_RBRACE, "}");
            sb_indent(&pr->out, pr->indent);
            sb_puts(&pr->out, "return 0;\n");
            pr->indent--;
            sb_puts(&pr->out, "}\n\n");
            pr->has_void_main = false;
        } else {
            emit_block(pr);
            sb_puts(&pr->out, "\n\n");
        }
        return;
    }
    tok_err(t, "expected top-level I, T, F, E, or C");
}

static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) die("cannot open '%s'", path);
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)sz + 1);
    if (!buf) die("out of memory");
    if (sz > 0 && fread(buf, 1, (size_t)sz, f) != (size_t)sz) die("read failed: '%s'", path);
    buf[sz] = '\0';
    fclose(f);
    return buf;
}

static StrBuf compile_pin_to_c(const char *src) {
    Parser pr = {0};
    pr.toks = lex(src);
    sb_puts(&pr.out,
        "/* generated by pin */\n"
        "#include <stdbool.h>\n"
        "#include <stdint.h>\n"
        "#include <stdio.h>\n"
        "#include <stdlib.h>\n"
        "#include <string.h>\n"
        "static inline void pi(int64_t x){printf(\"%lld\\n\",(long long)x);}\n"
        "static inline void pf(double x){printf(\"%g\\n\",x);}\n"
        "static inline void ps(const char* x){puts(x);}\n"
        "#define pin_str(d,lit) (memcpy((d),(lit),sizeof(lit)-1),sizeof(lit)-1)\n"
        "static inline uint64_t pin_i64(char* d,int64_t x){\n"
        "  static const char D[201]=\"0001020304050607080910111213141516171819\"\n"
        "    \"202122232425262728293031323334353637383940414243444546474849\"\n"
        "    \"505152535455565758596061626364656667686970717273747576777879\"\n"
        "    \"8081828384858687888990919293949596979899\";\n"
        "  uint64_t u=(uint64_t)x, neg=0;\n"
        "  if(x<0){*d++='-'; u=(uint64_t)0-u; neg=1;}\n"
        "  if(u<10){*d=(char)('0'+u); return neg+1;}\n"
        "  char t[20]; char* p=t+20;\n"
        "  while(u>=100){uint64_t q=u/100; p-=2; memcpy(p,D+(u-q*100)*2,2); u=q;}\n"
        "  if(u>=10){p-=2; memcpy(p,D+u*2,2);} else {*--p=(char)('0'+u);}\n"
        "  uint64_t n=(uint64_t)(t+20-p); memcpy(d,p,n); return neg+n;\n"
        "}\n\n");
    while (peek(&pr).kind != TK_EOF) emit_top(&pr);
    free(pr.toks.data);
    return pr.out;
}

static int run_cmd(char *const argv[]) {
    pid_t pid = fork();
    if (pid < 0) die("fork failed");
    if (pid == 0) { execvp(argv[0], argv); _exit(127); }
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) die("waitpid failed");
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

static char *default_out_name(const char *in) {
    size_t n = strlen(in);
    const char *base = (n > 4 && strcmp(in + n - 4, ".pin") == 0) ? in : in;
    size_t len = (n > 4 && strcmp(in + n - 4, ".pin") == 0) ? n - 4 : n;
    char *out = malloc(len + 5);
    memcpy(out, base, len);
    out[len] = '\0';
    if (strcmp(out, in) == 0) strcat(out, ".out");
    return out;
}

static bool is_cc_flag(const char *a) {
    return strncmp(a, "-l", 2) == 0 || strncmp(a, "-L", 2) == 0 ||
           strncmp(a, "-I", 2) == 0 || strncmp(a, "-D", 2) == 0 ||
           strncmp(a, "-Wl,", 4) == 0 || strcmp(a, "-pthread") == 0;
}

static void build_exe(const char *in_path, const char *out_path, const char *opt,
                      char **extra, int n_extra) {
    char *src = read_file(in_path);
    StrBuf c = compile_pin_to_c(src);
    free(src);
    char cpath[] = "/tmp/pin_XXXXXX";
    int fd = mkstemp(cpath);
    if (fd < 0) die("mkstemp failed");
    FILE *f = fdopen(fd, "wb");
    if (!f) die("fdopen failed");
    if (fwrite(c.data, 1, c.len, f) != c.len) die("write failed");
    fclose(f);
    free(c.data);
    const char *cc = getenv("PIN_CC");
    if (!cc || !*cc) cc = "cc";
    char **argv = calloc((size_t)(n_extra + 9), sizeof(char *));
    int k = 0;
    argv[k++] = (char *)cc;
    argv[k++] = "-std=c99";
    argv[k++] = "-pipe";
    argv[k++] = (char *)opt;
    argv[k++] = "-x";
    argv[k++] = "c";
    argv[k++] = cpath;
    for (int i = 0; i < n_extra; i++) argv[k++] = extra[i];
    argv[k++] = "-o";
    argv[k++] = (char *)out_path;
    argv[k] = NULL;
    int rc = run_cmd(argv);
    free(argv);
    unlink(cpath);
    if (rc != 0) die("C compiler failed (%d)", rc);
}

int main(int argc, char **argv) {
    if (argc < 2) die("usage: pin [c|build|run] <file.pin> [-o out] [-O0..-O3] [-lLIB -LDIR -IDIR -DDEF] [-- args...]");
    const char *cmd = argv[1];
    const char *in = argv[2];
    size_t clen = strlen(cmd);
    bool bare = (clen > 4 && strcmp(cmd + clen - 4, ".pin") == 0);
    if (bare) {
        in = cmd;
        cmd = "run";
    } else if (argc < 3) {
        die("usage: pin [c|build|run] <file.pin> [-o out] [-O0..-O3] [-lLIB -LDIR -IDIR -DDEF] [-- args...]");
    }
    if (strcmp(cmd, "c") == 0) {
        char *src = read_file(in);
        StrBuf c = compile_pin_to_c(src);
        fwrite(c.data, 1, c.len, stdout);
        free(c.data);
        free(src);
        return 0;
    }
    if (strcmp(cmd, "build") == 0) {
        char *out = NULL;
        const char *opt = "-O2";
        char **extra = calloc((size_t)argc, sizeof(char *));
        int n_extra = 0;
        for (int i = 3; i < argc; i++) {
            if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) out = argv[++i];
            else if (strncmp(argv[i], "-O", 2) == 0) opt = argv[i];
            else if (is_cc_flag(argv[i])) extra[n_extra++] = argv[i];
            else die("unknown flag: %s", argv[i]);
        }
        char *alloc_out = out ? NULL : default_out_name(in);
        build_exe(in, out ? out : alloc_out, opt, extra, n_extra);
        free(extra);
        free(alloc_out);
        return 0;
    }
    if (strcmp(cmd, "run") == 0) {
        const char *opt = "-O2";
        char **extra = calloc((size_t)argc, sizeof(char *));
        int n_extra = 0;
        int start = bare ? 2 : 3;
        while (start < argc) {
            if (strcmp(argv[start], "--") == 0) { start++; break; }
            if (strncmp(argv[start], "-O", 2) == 0) opt = argv[start++];
            else if (is_cc_flag(argv[start])) extra[n_extra++] = argv[start++];
            else break;
        }
        char bin[] = "/tmp/pin_bin_XXXXXX";
        int fd = mkstemp(bin);
        if (fd < 0) die("mkstemp failed");
        close(fd);
        build_exe(in, bin, opt, extra, n_extra);
        free(extra);
        char **run_argv = calloc((size_t)(argc - start + 2), sizeof(char *));
        run_argv[0] = bin;
        for (int i = start; i < argc; i++) run_argv[i - start + 1] = argv[i];
        int rc = run_cmd(run_argv);
        free(run_argv);
        unlink(bin);
        return rc;
    }
    die("unknown command: %s", cmd);
    return 1;
}
