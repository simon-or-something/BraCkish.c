#include <assert.h>
#include <ctype.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#define STRLENCMP(str1, str2) (strncmp(str1, str2, strlen(str1)))

#define ERROR(cond, ...)                                                       \
  do {                                                                         \
    if (!(cond)) {                                                             \
      fprintf(stderr, __VA_ARGS__);                                            \
      fflush(stderr);                                                          \
      assert(0);                                                               \
    }                                                                          \
  } while (0)

#define EFOPEN(file) ERROR((file), "file could not be opened\n")
#define EFCLOSE(close) ERROR(!(close), "file could not be closed\n")
#define EPAREN(nums) ERROR((nums), "file doesnt contain matching brackets\n")

#define SPARG(fb, span)                                                        \
  ((int)(span.end_idx - span.start_idx)), (fb + span.start_idx)
#define MIN(a, b) ((a < b) ? a : b)

// this is for... stuff... i guess
// variables can be balanced because the order actually doesnt matter
// TODO make the ast use this (just without the balancing)
typedef struct rbtree {
  void *data;
  void *key;
  enum { BLACK, RED } colour;
  struct rbtree *parent;
  struct rbtree *left;
  struct rbtree *right;
} rbtree;

typedef const char *const filebuf_t;

// the multiplier for the respective bracket
// this allows me to encode data, if index == ( -> -index; if index == ) ->
// index i couldve used an enum but i would much rather check because what if
// idx{0} = (
#define T_OBRAC "("
#define T_CBRAC ")"
#define T_COMM ";;"
#define T_MSEP "->"

// if it has a runtime identitiy (does it have src lvl differences) -> ast node
// ast nodes differentiate the syntax elements
// it doesnt care what that element represents
// grammar -> bnf. this is the bnf of brackish
/*
<program> ::= <list>*
<expr> ::= <list> | <symbol> | <literal>
<list> ::= "(" <expr>* ")"
<symbol> ::= <identifier> | <macro>
<literal> ::= <string> | <number>
 */

///////////////////////////////////////////////////////////////////////////////
// FILE READING
///////////////////////////////////////////////////////////////////////////////
// this accounts for the \0 by adding 1 to the actual size
// a rope (implemented as a tree) would be better (will do in the future)
long read_file_length(const char *const file_path) {
  static FILE *file = NULL;
  long size = 0;

  file = fopen(file_path, "r");
  EFOPEN(file);
  fseek(file, 0ull, SEEK_END);
  size = ftell(file);
  // rewind(file); // i dont know if i need this
  EFCLOSE(fclose(file));
  return size;
}
// this relies on the file buffer already being allocated
void read_file_into_buffer(const char *const file_path, char *const file_buffer,
                           const ulong file_len) {
  static FILE *file = NULL;
  file = fopen(file_path, "r");
  EFOPEN(file);
  fread(file_buffer, sizeof *file_buffer, file_len, file);
  EFCLOSE(fclose(file));
}
///////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////
// PRE PROCESSING
// - this removes whitespace, comments, and makes a tree of atoms
// - this returns a token stream (in my case a linked list)
// - functions in here should return a lexed tree (not an ast)
///////////////////////////////////////////////////////////////////////////////
// sentinel pre processing
// - read until known symbol appears
typedef enum {
  LC_NULL,
  LC_WHITESPC,
  LC_SYMB,
  LC_COMM,
  LC_OBRAC,
  LC_CBRAC,
  LC_OP,
  LC_STR,
  LC_NUM,
  LC_EOF,
  LC_MACRO,
} lexical_categories;
typedef struct subexpr {
  ulong start_idx;
  ulong end_idx;
} subexpr;
typedef struct lexical_cats {
  lexical_categories category;
  subexpr span;
  struct lexical_cats *next;
  struct lexical_cats *prev;
} lexical_cats;

#ifdef DEBUG
char *print_lex_cat(lexical_categories dt) {
  switch (dt) {
  case LC_NULL:
    return "LC_NONE";
  case LC_WHITESPC:
    return "LC_WHITESPC";
  case LC_SYMB:
    return "LC_SYMB";
  case LC_COMM:
    return "LC_COMM";
  case LC_OBRAC:
    return "LC_OBRAC";
  case LC_CBRAC:
    return "LC_CBRAC";
  case LC_OP:
    return "LC_OP";
  case LC_STR:
    return "LC_STR";
  case LC_NUM:
    return "LC_NUM";
  case LC_EOF:
    return "LC_EOF";
  case LC_MACRO:
    return "LC_MACRO";
  }
  return "LC_???";
}
#endif
void print_lex(lexical_cats *lir, filebuf_t file_buffer) {
  //*
  printf(" <- [0x%lu] %s - (%lu, %lu): '%.*s' -> \n", 0xffff & (ulong)lir,
         print_lex_cat(lir->category), lir->span.start_idx, lir->span.end_idx,
         SPARG(file_buffer, lir->span));
  // */
  // printf("%.*s", lir->span.end_idx - lir->span.start_idx, file_buffer +
  // lir->span.start_idx);
}

void inst_lex(lexical_cats *lex, lexical_categories lex_cat, ulong start,
              ulong end, lexical_cats *prev) {
  lex->category = lex_cat;
  lex->span.start_idx = start;
  lex->span.end_idx = end;
  lex->next = NULL;
  lex->prev = prev;
}

lexical_categories get_lexical_category(filebuf_t file_buffer, ulong start,
                                        ulong end) {
  if (isspace(file_buffer[start])) {
    return LC_WHITESPC;
  } else if (isalpha(file_buffer[start])) {
    return LC_SYMB;
  } else if (STRLENCMP(T_COMM, file_buffer + start) == 0) {
    return LC_COMM;
  } else if (STRLENCMP(T_OBRAC, file_buffer + start) == 0) {
    return LC_OBRAC;
  } else if (STRLENCMP(T_CBRAC, file_buffer + start) == 0) {
    return LC_CBRAC;
  } else if (file_buffer[start] == '"') {
    return LC_STR;
  } else if (isdigit(file_buffer[start])) {
    return LC_NUM;
  } else if (start >= end) {
    return LC_EOF; // technically irrelevant
  } else if (file_buffer[start] == '#' &&
             ((file_buffer[start - (start > 0)] == '\n') || start == 0)) {
    return LC_MACRO;
  } else if (isascii(file_buffer[start])) {
    return LC_OP;
  }
  printf("[debug]: '%c' is not a delimiter type\n", file_buffer[start]);
  return LC_NULL;
}
ulong peek_chr(filebuf_t file_buffer, ulong start, ulong end, char chr) {
  while (start < end && file_buffer[start] != chr) {
    start++;
  }
  return start;
}
ulong peek_typ(filebuf_t file_buffer, ulong start, ulong end, int(f(int))) {
  while (start < end && !f(file_buffer[start])) {
    start++;
  }
  return start;
}
ulong peek_str(filebuf_t file_buffer, ulong start, ulong end, char *str) {
  while (start < end && strncmp(file_buffer + start, str, strlen(str)) != 0) {
    start++;
  }
  return start;
}
ulong get_lexical_length(filebuf_t file_buffer, ulong start, ulong end) {
  lexical_categories current = get_lexical_category(file_buffer, start, end);

  switch (current) {
  case LC_NULL: {
    printf("[debug]: '%c' is not a delimiter type\n", file_buffer[start]);
    return start + 1;
  }
  case LC_WHITESPC: {
    while (get_lexical_category(file_buffer, ++start, end) == LC_WHITESPC)
      ;
    return start;
  }
  case LC_SYMB: {
    while (current != LC_OP && current != LC_WHITESPC && current != LC_OBRAC &&
           current != LC_CBRAC) {
      current = get_lexical_category(file_buffer, ++start, end);
    }
    return start;
  }
  case LC_COMM: {
    return peek_chr(file_buffer, start, end, '\n');
  }
  case LC_OBRAC: {
    return start + strlen(T_OBRAC);
  }
  case LC_CBRAC: {
    return start + strlen(T_CBRAC);
  }
  case LC_OP: {
    return MIN(peek_typ(file_buffer, start, end, isspace),
               MIN(peek_str(file_buffer, start, end, T_OBRAC),
                   peek_str(file_buffer, start, end, T_CBRAC)));
  }
  case LC_STR: {
    return peek_chr(file_buffer, start + 1, end, '"') + 1;
  }
  case LC_NUM: {
    bool was_point_seen = false;
    ulong number = start;
    while (current == LC_NUM || current == LC_OP) {
      current = get_lexical_category(file_buffer, ++start, end);
      if (file_buffer[start] == '.') {
        ERROR(!was_point_seen, "error at %.*s\n", (int)(start - number),
              file_buffer + number);
        was_point_seen = true;
      }
    }
    return start;
  }
  case LC_EOF: {
    return end;
  }
  case LC_MACRO: {
    return peek_chr(file_buffer, start + 1, end, '\n');
  }
  }
  ERROR(0, "a non enum member '%lu' was passed\n", start);
}

lexical_cats *lex_sentinel(filebuf_t file_buffer, ulong start, ulong end) {
  ulong cursor = start;
  ulong lex_end = 0;
  lexical_cats *root = NULL;
  lexical_cats *next = NULL;
  lexical_cats *curr = NULL;
  while (cursor < end) {
    lexical_categories lex_cat = get_lexical_category(file_buffer, cursor, end);
    lex_end = get_lexical_length(file_buffer, cursor, end);
    switch (lex_cat) {
    case LC_WHITESPC:
    case LC_COMM:
    case LC_EOF:
      break;
    case LC_NULL:
    case LC_SYMB:
    case LC_OBRAC:
    case LC_CBRAC:
    case LC_OP:
    case LC_STR:
    case LC_NUM:
    case LC_MACRO:
      // default:
      // do error handling in here
      // check the bnf here or so
      next = calloc(1, sizeof *next);
      inst_lex(next, lex_cat, cursor, lex_end, curr);
      if (!curr) {
        curr = next;
        root = next;
      } else {
        curr->next = next;
      }
      curr = next;
    }
    cursor = lex_end;
  }
  return root;
}
///////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////
// ABSTRACT SYNTAX TREE GENERATION
// - this makes an AST
/////////////p//////////////////////////////////////////////////////////////////
// can this immediately be evaluated / does this carry meaning or is it sugar
// what syntax construct is this?
typedef enum {
  TOK_NULL,
  TOK_LIST,
  TOK_MACRO,
  /*
  TOK_PROGRAM,
  TOK_CALL,
  TOK_IF,
  TOK_LOOP,
  TOK_LAMBDA,
  // */
  TOK_DEFINE,
  // TOK_LOOP_START,
  // TOK_LOOP_END,
  TOK_IDENT,
  TOK_STRING,
  TOK_NUMBER,
  TOK_DEBUG,
  TOK_OPERATOR,
  // TOK_SCOPE_EXPORT,
  // TOK_SCOPE_INJECT,
  // TOK_SCOPE_BIND,
  // TOK_MACRO,
  /*
  TOK_TYPE_DECL,
  TOK_FIELD_DECL,
  TOK_MEMBER,
  */
} token_kind;

char *print_tok_kin(token_kind tk) {
  switch (tk) {
  case TOK_NULL: {
    return "TOK_NULL";
  }
  case TOK_LIST: {
    return "TOK_LIST";
  }
    /*
  case TOK_PROGRAM: {
    return "TOK_PROGRAM";
  }
  case TOK_CALL: {
    return "TOK_CALL";
  }

  case TOK_IF: {
    return "TOK_IF";
  }
  case TOK_LAMBDA: {
    return "TOK_LAMBDA";
  }
    */
  case TOK_MACRO: {
    return "TOK_MACRO";
  }
  case TOK_DEFINE: {
    return "TOK_DEFINE";
  }
  case TOK_IDENT: {
    return "TOK_IDENT";
  }
  case TOK_STRING: {
    return "TOK_STRING";
  }
  case TOK_NUMBER: {
    return "TOK_NUMBER";
  }
  case TOK_DEBUG: {
    return "TOK_DEBUG";
  }
  case TOK_OPERATOR: {
    return "TOK_OPERATOR";
  }
  }
  return "TOK_???";
}
typedef struct ast_node {
  token_kind self;
  struct ast_node *children_ll;
  struct ast_node *prev, *next;
  struct ast_node *parent;
  subexpr span;
  bool macro;
} ast_node;
void ast_push(ast_node *ast_child, ast_node *to_apppend) {
  while (ast_child->next) {
    ast_child = ast_child->next;
  }
  ast_child->next = to_apppend;
}
void inst_ast_node(ast_node *astn, token_kind self, subexpr span,
                   ast_node *par) {
  astn->self = self;
  astn->span.start_idx = span.start_idx;
  astn->span.end_idx = span.end_idx;
  astn->parent = par;
}

void print_ast(ast_node *node, filebuf_t file_buffer, ulong depth) {
  for (ulong pad = 0; pad < depth; ++pad) {
    printf("│  ");
  }
  printf("├─ [0x%lu] %s - (%lu, %lu): '%.*s'\n", 0xffff & (ulong)node,
         print_tok_kin(node->self), node->span.start_idx, node->span.end_idx,
         SPARG(file_buffer, node->span));
  for (ast_node *n = node->children_ll; n; n = n->next) {
    print_ast(n, file_buffer, depth + 1);
  }
}
token_kind map_token(lexical_categories lex_cat) {
  switch (lex_cat) {
  case LC_NULL:
  case LC_WHITESPC:
  case LC_COMM:
  case LC_CBRAC:
  case LC_EOF:
    return TOK_NULL;
  case LC_SYMB:
    return TOK_IDENT;
  case LC_OBRAC:
    return TOK_LIST;
  case LC_OP:
    return TOK_OPERATOR;
  case LC_STR:
    return TOK_STRING;
  case LC_NUM:
    return TOK_NUMBER;
  case LC_MACRO:
    return TOK_MACRO;
  }
  ERROR(0, "this category has no matched token: %s", print_lex_cat(lex_cat));
  return TOK_NULL;
}
ast_node *gen_ast_lazy(lexical_cats *lex /*, filebuf_t file_buffer*/) {
  // sentinel, in case the program contains multiple instances of (program)
  // ast_node *root = calloc(1, sizeof *root);
  ast_node *curr = calloc(1, sizeof *curr); // root;
  ast_node *new = NULL;
  // const char *buffer_pos = NULL;

  for (; lex; lex = lex->next) {
    // buffer_pos = file_buffer + lex->span.start_idx;
    // ulong lex_len = lex->span.end_idx - lex->span.start_idx;
    switch (lex->category) {
      // dont handle whitespace or non code parts
    case LC_NULL:
    case LC_WHITESPC:
    case LC_COMM:
      break;
    case LC_OBRAC: {
      new = calloc(1, sizeof *new);
      inst_ast_node(new, TOK_LIST, lex->span, curr);
      if (!curr->children_ll) {
        curr->children_ll = new;
      } else {
        ast_push(curr->children_ll, new);
      }
      curr = new;
      break;
    }
    case LC_CBRAC: {
      curr = curr->parent;
      break;
    }
      // while default exists, i want it to give me errors i can reason with
    case LC_SYMB:
    case LC_OP:
    case LC_STR:
    case LC_NUM:
    case LC_EOF:
    case LC_MACRO: {
      // here is where things become functions
      new = calloc(1, sizeof *new);
      /*
      if (strncmp("program", buffer_pos, lex_len) == 0) {
        inst_ast_node(new, TOK_PROGRAM, lex->span, curr);
      } else / *if (strncmp("print", buffer_pos, lex_len) == 0) // */
      { inst_ast_node(new, map_token(lex->category), lex->span, curr); }
      if (map_token(lex->category) == TOK_MACRO) {
        new->macro = true;
      }
      if (!curr->children_ll) {
        curr->children_ll = new;
      } else {
        ast_push(curr->children_ll, new);
      }
      break;
    }
    }
  }
  // this assumes that all brackets were closed properly
  // muhahahahaha
  return curr;
}
///////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////
// SEMANTIC ANALYSIS
///////////////////////////////////////////////////////////////////////////////
// variable: defloc, defkey, deflate
// function: define, unfine, inflate
// keywords: delete, program, load
typedef struct {
  ulong argc;
  subexpr span;
} macro;

void resolve_macro(ast_node *node, filebuf_t file_buffer) {
  printf("%.*s\n", SPARG(file_buffer, node->span));
}

void strim(char *str, ulong *start, ulong *end) {
  while (isspace(str[*start])) {
    (*start)++;
  }
  while (isspace(str[*start + *end])) {
    (*end)--;
  }
}

void resmac(char *macro_str, char *str) {
  printf("%s\n", macro_str);
  printf("%s\n\n", str);

  ulong sep = peek_str(macro_str, 0, strlen(macro_str), T_MSEP);

  // this is the macro pattern
  ulong start_macro = peek_typ(macro_str, 1, strlen(macro_str), isspace);
  ulong end_macro = sep - 1;
  strim(macro_str, &start_macro, &end_macro);
  printf("|%.*s|\n", (int)(end_macro - start_macro), macro_str + start_macro);

  // this is the resolved pattern
  ulong start_format = sep + strlen(T_MSEP);
  ulong end_format = strlen(macro_str);
  strim(macro_str, &start_format, &end_format);
  printf("|%.*s|\n", (int)(end_format - start_format),
         macro_str + start_format);

  rbtree macro_pref_args = {0};
  rbtree macro_suff_args = {0};
}

///////////////////////////////////////////////////////////////////////////////

int main(int argc, char *argv[], char *envp[]) {
  if (argc == 0) {
    // TODO print the help here and return
    printf("brackish.c\n");
    (void)argv;
    (void)envp;
  }
  // reads the file contents
  const char *file = "./test.brac";
  const long file_len = read_file_length(file);
  if (file_len < 0) {
    return 1;
  }
  char buffer[file_len];
  memset(buffer, 0, (ulong)file_len);
  read_file_into_buffer(file, buffer, (ulong)file_len);

  lexical_cats *lex = lex_sentinel(buffer, 0, (ulong)file_len);

  /*
  for (lexical_cats *l = lex; l; l = l->next) {
    print_lex(l, buffer);
  }
  // */
  printf("\n");

  ast_node *ast = gen_ast_lazy(lex /*, buffer*/);
  // print_ast(ast, buffer, 0);
  resmac("# %a ° %b -> (%a (%b _))", "(print ° (* _ 2) 69420 1337 80085)");
  return 0;
}
