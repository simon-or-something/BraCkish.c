# compromise: %sym isn't a syntactic object
# compromise: context-full grammar. context free would not differentiate between tokens based on file location

from sys import argv, maxsize
from enum import Enum
import re
from typing import Any, Iterable

with open("./test.brac", "r") as brackish:
    contents = brackish.read()

class brac_exc(Exception):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
class lexeme_exc(brac_exc):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
class parse_exc(brac_exc):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
################################################################################
class Lexeme_Type(Enum):
    LT_NULL = 0
    LT_WHITESPC = 1
    LT_SYMB = 2
    LT_COMM = 3
    LT_OBRAC = 4
    LT_CBRAC = 5
    LT_OP = 6
    LT_STR = 7
    LT_NUM = 8
    LT_EOF = 9
    LT_MACRO = 10

if (1):
    Lexeme_Type = Enum("Lexeme_Type", [(elem, idx) for idx, elem in enumerate([
        "LT_NULL",
        "LT_WHITESPC",
        "LT_SYMB",
        "LT_COMM",
        "LT_OBRAC",
        "LT_CBRAC",
        "LT_OP",
        "LT_STR",
        "LT_NUM",
        "LT_EOF",
        "LT_MACRO"
    ])])

class lexeme_t:
    #__match_args__ = ["l_type"]
    def __init__(self, l_type: Lexeme_Type, regex: re.Match, offset: int, unit: str):
        self.l_type = l_type
        self.regex = regex
        self.offset = offset
        self.tr_unit = unit.splitlines(keepends=True)

        mock_offset = offset
        for idx, line in enumerate(self.tr_unit):
            if mock_offset > (length := len(line)):
                mock_offset -= length
            else:
                self.at = (idx, offset)
    def get(self):
        if self.regex is None:
            return None
        return self.regex.group()
    def where(self):
        if self.regex is None:
            return (-1, -1)
        return self.at
    def type(self):
        return self.l_type
    def __str__(self):
        return f"{self.regex.group().__repr__()} @({', '.join(map(str, self.at))})"
        #return f"{self.__class__.__name__}<#{self.l_type}; :{self.regex}:; ++{self.offset} (@({', '.join(map(str, self.where))}))>"

def get_next_lexeme(string: str, offset: int) -> lexeme_t:
    strode = string[offset::]
    if ((regex := re.match(r"^\s+", strode))):
        return lexeme_t(Lexeme_Type.LT_WHITESPC, regex, offset, string)
    if ((regex := re.match(r"^[A-Za-z_]\w*", strode))):
        return lexeme_t(Lexeme_Type.LT_SYMB, regex, offset, string)
    if ((regex := re.match(r"^;;.*\n", strode))):
        return lexeme_t(Lexeme_Type.LT_COMM, regex, offset, string)
    if ((regex := re.match(r"^\(", strode))):
        return lexeme_t(Lexeme_Type.LT_OBRAC, regex, offset, string)
    if ((regex := re.match(r"^\)", strode))):
        return lexeme_t(Lexeme_Type.LT_CBRAC, regex, offset, string)
    if ((regex := re.match(r"^\"(?:\\.|[^\"\\])*\"", strode))):
        return lexeme_t(Lexeme_Type.LT_STR, regex, offset, string)
    # operator
    if ((regex := re.match(r"^\d+[.\d]*", strode))):
        return lexeme_t(Lexeme_Type.LT_NUM, regex, offset, string)
    if ((regex := re.match(r"^(?:(?!;;)[^\w\s()])+", strode))):
        return lexeme_t(Lexeme_Type.LT_OP, regex, offset, string)
    raise lexeme_exc(f"illegal symbol: {string[offset]}");

def lex() -> Iterable[lexeme_t]:
    offset = 0
    lexemes: Iterable[lexeme_t] = []
    # this makes the lexemes
    while (len(contents[offset::]) > 0):
        lexeme = get_next_lexeme(contents, offset)
        l_type, re_match, offset = lexeme.l_type, lexeme.regex, lexeme.offset
        if (re_match != None):
            lexemes.append(lexeme_t(l_type, re_match, offset, contents))
            offset += len(re_match.group())
    lexemes = filter(lambda l: getattr(l, "l_type") not in {Lexeme_Type.LT_COMM,
                                                            Lexeme_Type.LT_WHITESPC,
                                                            Lexeme_Type.LT_EOF},
                     lexemes)
    return lexemes
################################################################################
class node_t:
    def __init__(self, parent, tok: lexeme_t | None):
        self.parent: node_t = parent
        self.lexeme = tok
        self.children = []
    def __iter__(self):
        return iter(self.children)
    def __str__(self):
        return f"{self.__class__.__qualname__}<{self.parent.__class__.__qualname__}> -> {self.lexeme}"
    def push(self, elem):
        self.children.append(elem)
        return self.children[-1]

class list_t(node_t):
    def __init__(self, parent):
        super().__init__(parent, None)

# stmt decl expr
class atom_t(node_t): ...
class number_t(atom_t): ...
class string_t(atom_t): ...
class symbol_t(atom_t): ...

class form_t (node_t): ...
class funct_t (form_t): ...  # operators, lambdas, functions
class extra_t (form_t): ...  # macros

def gen_tree(lexemes: Iterable[lexeme_t]) -> node_t:
    tree = node_t(None, None)
    current = tree
    # this generates the tree structure and simply cares about whether something is a symbol or something else
    for lexeme_ in lexemes:
        match (lexeme_.type()):
            case Lexeme_Type.LT_SYMB:
                current.push(symbol_t(current, lexeme_))
            case Lexeme_Type.LT_OBRAC:
                current = current.push(list_t(current))
            case Lexeme_Type.LT_CBRAC:
                current = current.parent
            case Lexeme_Type.LT_OP:
                current.push(form_t(current, lexeme_))
            case Lexeme_Type.LT_STR:
                current.push(string_t(current, lexeme_))
            case Lexeme_Type.LT_NUM:
                current.push(number_t(current, lexeme_))
            case Lexeme_Type.LT_MACRO:
                current.push(extra_t(current, lexeme_))
            case _:
                pass
    return tree



def lower_ast(node: node_t, parent_stack: Iterable):
    for child in node:
        lower_ast(child, [*parent_stack, node.lexeme.get()])

def gen_ast(tree: node_t) -> node_t:
    ast = tree
    # this then properly makes the ast
    print_ast(tree, 0)
    return ast

def print_ast(node: node_t, depth: int) -> None:
    print("|" * depth + "[%s] %s" % ("", node))
    for chld in node:
        print_ast(chld, depth + 1)

gen_ast(gen_tree(lex()));
