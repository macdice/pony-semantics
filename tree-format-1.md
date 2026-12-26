# The tree format, version 1

A `.trees` file, such as `pony-0.78.2.trees`, says what the trees are
that a release's type rules match: `(call F ARGS NAMED)`, `(nom X
TARGS)` and the rest, and how each comes from the tree ponyc's parser
makes, which the `.grammar` file describes.  `rules-format-4.md` says
how the rules use them; `tools/check-trees` checks an implementation's
own trees against the file.

This document describes version 1, the version a file names with
`(format 1)`.  It is read as the rules files are: the same
s-expressions.

## Why not ponyc's tree

The rules' trees are ponyc's with what checking doesn't need taken
away: tokens that only hold others, absent children, the nesting of
`elseif`.  They stay close to what the program says.  ponyc's sugar pass
comes before its type checker, but these are not its result: `for` and
`with` are still there, a lambda is not yet an object, `a + b` not yet
`a.add(b)`.  Where the difference shows, in a message or an order, the
rules say so.

(The `.syntax` and `.eval` files are over ponyc's own trees, which are
something else.  See the README.)

## The file

| Form | Meaning |
|------|---------|
| `(format 1)`, `(pony VERSION)` | the format, and the release |
| `(sort NAME DOC)` | a kind of tree, such as an expression |
| `(tree SORT TEMPLATE DOC (FIELD SHAPE)... [(from ...)] [(parts PART...)])` | one of the forms a tree of that sort has |
| `(record NAME DOC (PART SHAPE)... [(from ...)])` | a value whose representation is the implementation's own, and its parts |
| `(part NAME DOC SHAPE [(from ...)])` | what `node-part` gives of a node, beyond its shape |

In a TEMPLATE a symbol of capital letters is a field, and any other
symbol stands for itself, as in the rules file's vocabulary.  So `(call F
ARGS NAMED)` is a list of four, the symbol `call` first; `(seq . ES)` has
any number of elements after `seq`, together the list ES; and `(X . E)` is
a pair.

### Shapes

| SHAPE | A value that is |
|-------|-----------------|
| a sort's or a record's name | one of those |
| `name` | a symbol: a name in the program, an operator, a capability |
| `string`, `integer`, `float` | that |
| `boolean` | `t` or `nil` |
| `any` | anything: described elsewhere |
| `(maybe SHAPE)` | the SHAPE, or `nil` |
| `(list SHAPE)` | a list of any number of them, `nil` for none |
| `(or SHAPE...)` | one of them |
| `(one-of SYMBOL...)` | one of the symbols |

`expr` allows `nil` itself: see below.

### Where a tree comes from

`(from (TOKEN (FIELD CHILD)...)...)`: each TOKEN is a kind of node in
ponyc's tree, after its production's `reorder`, that makes one of these;
each FIELD is made from the node's child number CHILD, from 0.  Instead
of a number:

- `each`: the field is the list of what the children make;
- `value`: the token's own value;
- `line`: the token's line.

A child that only holds a list (`TK_POSITIONALARGS`, `TK_PARAMS`,
`TK_CASES`...) makes the list of what its children make.  A field with
no entry is made in a way the DOC describes.

A tree made from several nodes has an entry for each, with the fields it
gives: `a.b[C]` is a `TK_QUALIFY` around a `TK_DOT`, and together they
make one `dot`.

## What holds everywhere

**Nothing is `nil`.**  A `TK_NONE` child is `nil`: a type left out, no
`else`, no arguments.  An empty sequence is `nil` too.  So the rules
can't tell a missing body from an empty one, and don't need to.

**A sequence of one is that expression.**  ponyc wraps most expressions
in a `TK_SEQ`; here only two or more make a `seq`.  Parentheses leave no
node.

**A node is itself.**  Two expressions written alike are two nodes, and
the rules compare nodes with `eq?`.  An implementation whose parts are in
a table keyed by the node must not merge equal ones.  There is one
exception: a match's cases that share a body share its node.

**Names are symbols, spelt as the program spells them**, with a prime if
it has one.  A type in another package is a single name, `P.Foo`, P being
the alias the file's `use` gives it.  A Pony name can be `nil` or `t`, and
must not be confused with false and true.

**Whether a name is a type is told by its spelling**: `Foo` and `_Foo`
are `typeref`s, `foo` and `_foo` are `ref`s, `_` alone is `dontcare`.

**A capability set** is written as in the rules files, `:read` for
Pony's `#read`.

**Order.**  ponyc visits a node's children in order, and so finds errors
in order; an implementation that makes the trees as it goes should too.

## Names the parser makes

- **An object literal's class** is `$objectN`, N the index, among the
  file's tokens from 0, of the first token of its members (or of its
  `end`).
- **A lambda type's interface** is `$lambdaN`, N the index of its first
  token, unless it has type parameters of its own, when it has none.  It
  is an interface with one method, `fun apply`, with the lambda type's
  receiver capability, parameters named `p1`, `p2`..., result and `?`.
  Its type parameters are those in scope, the method's first, that the
  lambda type names.  Its capability is `ref`, or `val` if bare.

These numbers only make the names different, but rules and messages do
look for a leading `$lambda`.

- **A hidden name** (the part `hygienic`) is `$M$N`, as ponyc's sugar
  pass numbers them, since a message can show one.  M is the module's
  number, 1 for a program of one.  N counts from 0 in each file, in the
  order the nodes are met: one for each `for` (one for each iterator,
  where its iterator is a tuple of them), one for each binding of a
  `with`, one for each lambda type.

## What the trees leave out

Some of ponyc's syntax errors are about things these trees don't keep,
so an implementation has to look for them in ponyc's tree, before or
while it makes these: semicolons and what shares a line; mixed operators
without parentheses; a receiver, a capture or a lambda parameter that
isn't allowed; code after a jump; annotations out of place.  `.errors`
lists the syntax pass's messages.  If the parser or the syntax pass finds
an error, ponyc goes no further, so the trees need only be right for
programs without one.

## Writing trees down

For comparing implementations, and for `tools/check-trees`, trees are
written so, one form for each file:

    (file "main.pony"
      (module
        (uses USE...)
        (ffi FFI-DECLARATION...)
        (entities ENTITY...)))

A record is written as its name and then each of its parts, in the order
the `.trees` file has them, `(PART VALUE...)` for a `(list ...)` and
`(PART VALUE)` for anything else:

    (entity (kind primitive) (name P) (tparams) ... (alias nil) (cap nil) (annotations))

Names are written as symbols, but between bars, `|x'|`, if they have a
prime or are `nil` or `t`.  A string literal is its bytes, whatever they
are, so in a string every byte but printable ASCII, `\n` and `\t` is
written `\xHH`, two lower-case hexadecimal digits.  A float is written
with a point or an exponent.  Parts of nodes aren't written.
