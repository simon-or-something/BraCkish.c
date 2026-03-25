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

// the multiplier for the respective bracket
// this allows me to encode data, if index == ( -> -index; if index == ) ->
// index i couldve used an enum but i would much rather check because what if
// idx{0} = (
#define T_OBRAC "("
#define T_CBRAC ")"
#define T_COMM "$"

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
  LC_NONE,
  LC_WHITESPC,
  LC_SYMB,
  LC_COMM,
  LC_OBRAC,
  LC_CBRAC,
  LC_OP,
  LC_STR,
  LC_NUM,
  LC_EOF,
} lexical_categories;
typedef struct subexpr {
  ulong open_index;
  ulong closed_index;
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
  case LC_NONE:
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
  }
  return "LC_???";
}
#endif
void print_lex(lexical_cats *lir, const char *const file_buffer) {
  //*
  printf(" <- [0x%lu] %s - (%lu, %lu): '%.*s' -> \n", 0xffff & (ulong)lir,
         print_lex_cat(lir->category), lir->span.open_index,
         lir->span.closed_index,
         (int)(lir->span.closed_index - lir->span.open_index),
         file_buffer + lir->span.open_index);
  // */
  // printf("%.*s", lir->span.closed_index - lir->span.open_index, file_buffer +
  // lir->span.open_index);
}

void inst_lex(lexical_cats *lex, lexical_categories lex_cat, ulong start, ulong end,
              lexical_cats *prev) {
  lex->category = lex_cat;
  lex->span.open_index = start;
  lex->span.closed_index = end;
  lex->next = NULL;
  lex->prev = prev;
}

lexical_categories get_lexical_category(const char *const file_buffer,
                                        ulong start,
                                        __attribute__((unused)) ulong end) {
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
  }
  printf("[debug]: '%c' is not a delimiter type\n", file_buffer[start]);
  return LC_NONE;
}
ulong peek_chr(const char *const file_buffer, ulong start, ulong end,
               char chr) {
  while (start < end && file_buffer[start] != chr) {
    start++;
  }
  return start;
}
ulong get_lexical_length(const char *const file_buffer, ulong start,
                         ulong end) {
  lexical_categories current = get_lexical_category(file_buffer, start, end);
  ;
  switch (current) {
  case LC_NONE: {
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
    printf("todo: op\n");
    return start + 1;
  }
  case LC_STR: {
    return peek_chr(file_buffer, start + 1, end, '"') + 1;
  }
  case LC_NUM: {
    bool was_point_seen = false;
    ulong number = start;
    while (current == LC_NUM || file_buffer[start] == '.') {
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
  }
  ERROR(0, "a non enum member '%lu' was passed\n", start);
}

lexical_cats *lex_sentinel(const char *const file_buffer, ulong start, ulong end) {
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
    default:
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
///////////////////////////////////////////////////////////////////////////////
// can this immediately be evaluated / does this carry meaning or is it sugar
typedef enum {
  TOK_NULL,
  TOK_PROGRAM,
  TOK_CALL,
  TOK_IF,
  TOK_LAMBDA,
  TOK_IDENT,
  TOK_STRING,
  TOK_NUMBER,
  TOK_DEBUG
} token_kind;
typedef struct {
  token_kind self;
  token_kind *children;
  ulong num_child;
} ast_node;
ast_node *gen_ast_lazy(lexical_cats *lex) {
  ast_node *root;
  ast_node *current;
  while (lex) {
    
  }    
  return root;
}
///////////////////////////////////////////////////////////////////////////////

int main(__attribute__((unused)) int argc,
         __attribute__((unused)) char *argv[]) {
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

  for (lexical_cats *l = lex; l; l = l->next) {
    print_lex(l, buffer);
  }
  return 0;
}
