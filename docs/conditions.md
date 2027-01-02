# EMIT — conditions

**Status: the design of steps 3 and 4 of [`places.md`](places.md) (Claude, 2027-01-02, D3054–D3058). Piece 1, the questions in the IR, is built (D3070–D3074); the rest is not.**

## In one paragraph

A program asks yes-or-no questions of its numbers: is `a` less than `b`, does `a + b` fit, was there a carry. A machine answers several of them with one
instruction, and keeps the answers somewhere: in flags, in a field of a condition register, in a predicate, in an ordinary register. In the IR each
question is an operation of its own with one result, and nothing says which of them a machine answers together. The engine works that out from the
semantics of the forms. It chooses by cost where each answer is kept, and how answers are joined. A target names no condition code, no fused
compare-and-branch and no carry flag. It describes its instructions.

## What is wrong today

- **AArch64 has 536 lines for this** in `conds`, `carry`, `zero` and `flags`, and about 400 more in `select` and `rules`. Nothing in them serves another target.
- **The other targets refuse** a branch on two joined conditions, a condition used as a number, and an addition of two words
  ([`power.md`](power.md), rows 3, 4, 12). They compare twice for `a < b` and `b < a` (row 1).
- **An operation in a `flag` mode had two results**, so it was no node of the optimiser's graph. `opt/flags.sysl`, 435 lines, did for these what the
  graph does for everything else: constants, rules, facts, and finding the same operation made earlier. Piece 1 ended this.

## Questions in the IR (D3054)

**A pure operation has one result.** The `flag` modes go. What they said is two operations over the same operands:

| today | instead |
|---|---|
| `%r, %f = add.flag.s %a, %b` | `%r = add.wrap %a, %b`; `%f = add.over.s %a, %b` |
| `%r, %c = add.carry.flag.u %a, %b, %c0` | `%r = add.carry.wrap %a, %b, %c0`; `%c = add.carry.over.u %a, %b, %c0` |

`over.S` is an `i1`: whether the exact result does not fit, read as signed or as unsigned. It exists only where no comparison says the same, for each
meaning has one spelling:

| question | spelling |
|---|---|
| `add` overflows | `add.over.s`, `add.over.u` |
| `sub` overflows, signed | `sub.over.s` |
| `sub` overflows, unsigned | `cmp.ult %a, %b` |
| `mul` overflows | `mul.over.s`, `mul.over.u` |
| `neg` overflows | `cmp.eq %a, MIN` signed; `cmp.ne %a, 0` unsigned |
| `abs` overflows | `cmp.eq %a, MIN` |
| a link of an addition carries out, or overflows at the top | `add.carry.over.u`, `add.carry.over.s` |
| a link of a subtraction borrows | `cmp.borrow.ult`, as now |
| a link of a subtraction overflows at the top | `sub.borrow.over.s` |
| signed or unsigned | `or` of the two |

`cmp.borrow` was already a question by itself. This makes it the rule and not the exception. The `trap` and `poison` modes stay: each has one result.

**What follows.** All of these are nodes, so the graph's own rules, facts and sharing serve them, and most of `opt/flags.sysl` has nothing left to do. A value
whose question nobody asks is a plain addition with no pass to say so. A front end writes one operation more.

**What it costs.** Two operations that one instruction makes may drift apart, and then the work is done twice: the answer is right and the code is longer. The
engine must bring them together (§ One setter, several answers), and it needs that in any case for two comparisons of the same operands.

**They do drift, over the edge of a block.** In `if (add_overflow(a, b, &r)) return 7; return r;` the graph wrote the sum below the branch, and 69 of
176 small probes were longer on AArch64 at `-O1`. So the optimiser writes a value and its question in one block, the earlier (D3074). Within a block
AArch64's selector finds them (D3070, D3073), until the shared one does by price.

## No value with three outcomes (D3055)

An *order* type, with `less`, `equal` and `greater` read from it, would say in the IR that `a < b` and `b < a` are one comparison. It is not taken:

- It says so of comparisons alone. Overflow, carry and the sign of a sum need the same thing, and would each need a type.
- It would say one thing where machines differ. `cmp` on AArch64 answers the signed and the unsigned order at once, `cmpd` on Power the signed one only, and
  RISC-V's `slt` one question.
- Every pass would meet a type that is no number, and look through two operations to see one comparison.

The engine has the notion, where it costs nothing. Two integers stand in one of five ways: equal, or below or above as signed and below or above as unsigned. **A
comparison is a set of those five.** Exchanging the operands exchanges below and above, `not` is the complement, and `and` and `or` of two
comparisons of the same operands are the intersection and the union. Two floats stand in one of four ways, unordered being the fourth.
So these facts are derived and not listed: `a ≤ b and a ≠ b` is `a < b`, for integers and floats, in one rule.

## What a form answers (D3056)

Two tables are worked out from the semantics, each from one kind of form:

1. **Readers.** A form that branches, selects or makes a number depending on some stored bits reads a *predicate* of them: a truth table over those bits.
   Predicates with equal tables are one, and complements are each other's `not`.
2. **Setters.** For each form that writes those bits, and each predicate some reader has, which question about the form's operands is it? The
   candidates are the questions above, and comparisons of the form's own result with 0. They are run on sample inputs, and what is left is proved as rules are.

| setter | predicate | question |
|---|---|---|
| `cmp a, b` | `n ≠ v` | `cmp.slt a, b` |
| `cmp a, b` | `c = 0` | `cmp.ult a, b` |
| `adds a, b` | `v` | `add.over.s a, b` |
| `adds a, b` | `c` | `add.over.u a, b` |
| `adds a, b` | `z` | `cmp.eq (add a, b), 0` |
| `add. a, b` | the third bit of field 0 | the same |
| `tst a, b` | `z` | `cmp.eq (and a, b), 0` |

So a test of bits, a comparison with a negated constant and the carry of an addition are rows, found in one way. The tables grow with setters **plus** readers,
where today's fused pairs grow with their product. A borrow kept inverted, as on AArch64, or as it is, as on Bitty8, is a different predicate for the same
question, and nobody has to remember which.

**A link reads a predicate too.** `adc`'s third operand is the predicate `c`, and `sbc`'s is its complement. `add.carry a, b, %q` is covered by `adc` where
the answer to `%q` is kept as the predicate `adc` reads.

## Where an answer is kept (D3057)

Each condition is priced in the places its readers can read it:

| place | on | a reader |
|---|---|---|
| predicate `p` of some stored bits | flags (AArch64, Bitty8, the 48K); a condition field (Power); a predicate register (Hexagon) | a conditional branch, a select, a link |
| a number, 0 or 1 | every machine | arithmetic, a store, a call |
| the branch itself | RISC-V's `blt`, AArch64's `cbz` and `tbz`, Hexagon's jump on a register | the branch |

The price of a condition in a place is the least over these, and each may be taken again inside another:

- **a setter's row** for the question, its complement, or the question with its operands exchanged;
- **`not`**: the complement, which costs nothing where a reader has it;
- **`and`, `or`, and a `select` of conditions**: a form whose semantics joins them. `ccmp` is `select(p, compare(a, b), constant)`, `crand` is `and` of two
  bits, and over 0 and 1 `and` is `and`. Which operand comes first is settled by trying both;
- **from a number**: a comparison with 0, or the branch that makes one;
- **to a number**: the reader that gives 1 and 0 (`cset`, `slt`), or a select of the constants 1 and 0.

`better_first`, `on_flags` and the order of the attempts in `branch_if` go, for each was a guess at this price. A limit on the depth of a chain stays, since the
search must end, and it belongs to the engine.

**Joining or branching twice** is not decided here. Two tests joined in the IR are joined in the code. The choice is made earlier, where the program's branches
still are, with the two prices a target owes it ([`power.md`](power.md) § Joining conditions).

## One setter, several answers (D3058)

Within a block, a setter is known by its form and its operands, as a pure value is. A question whose answer a setter already made costs only its reading.

- **Kept in registers** (Power, Hexagon) there is nothing more to it: the field is a value, and the allocator keeps it while it is read. Reading one bit of it is
  naming a part of a register, and costs no instruction.
- **Kept in flags**, there is one set of them. The selector keeps a *ledger*: which setter each unit was last written by. A reader that finds its setter there
  reads it. One that does not has the setter made again just before it, or reads the number if one was made, whichever is cheaper. So a wrong guess
  costs an instruction and never an answer, and the state verifier proves it as it does now (D1181).

**A value and its question.** When `add.wrap a, b` is chosen and a question with the same operands is still waiting, the form that answers both is priced against
the two apart. `adds` wins on AArch64, where it costs what `add` does. `add.` wins on Power only where field 0 is free up to the last reader. RISC-V
has no such form, and the question is a comparison made by itself.

## What is built, in order

| piece | what | shown by |
|---|---|---|
| 1, built | the IR's questions: `over`, and the `flag` modes gone, in the parser, printer, verifier, interpreter, legalisation, optimiser and fuzzer | the same answers from `conform` and the fuzzer; fewer lines in `opt/flags.sysl` |
| 2 | the two tables, derived and checked, for every target | a table for each target, read by a person; a broken semantics changes it |
| 3 | conditions by price in the shared selector: branches on any condition, joined conditions, numbers, immediates, one setter for several readers | `power.md` rows 1–4, 7 and 17; Hexagon's ignored tests |
| 4 | links and overflow: the ledger for flags, a value with its question | two-word addition on Power, Hexagon, Bitty8 and the 48K; `power.md` rows 8 and 12 |
| 5 | AArch64 on the same | `conds`, `zero`, `flags` and `carry` deleted |

**The bar** is `places.md`'s for each step, and the cost of compiling is measured before a piece lands, not after. The tables are facts of a target, so they belong with what will
be made ahead of time and not at each start.

**Piece 5 waits for AArch64's integers to be selected by the shared selector** (step 7 of `places.md`). Its four files are asked by its own
selector, which cannot use these places. Until then AArch64 gains from piece 1 alone, and must lose nothing by it: its selector has to find a value and its
question side by side, as `adds` and one reading. That is the one place where this design costs target code for a time.

## What would show this to be wrong

- A target needs a line that names a condition code, other than in the semantics of a form.
- After piece 1 a program runs more instructions on AArch64, because a sum and its overflow were not brought together.
- The price of a condition takes longer to work out than the 3 % allows.
- A machine keeps an answer in a way that is no predicate of stored bits. Power's summary overflow, which stays set until it is cleared, is the nearest: it answers a question
  about every addition since. It is left out.

## Open

- **A condition kept in flags over a block's edge.** Left out, as in `places.md`. Loops that count down on AArch64 would gain.
- **A comparison of several limbs for equality.** Bitty8 and the 48K have links whose zero flag stays clear once it is, so one chain answers it. It is a question of the
  whole number, and the table above asks of one form only. AArch64 does it with `ccmp`, which the prices above find from an `and` of equalities.
- **Floats.** The sets of four outcomes cover the questions. Which forms answer them waits for a target of the shared selector with floats.
