# EMIT — Power ISA

**Status: described and selected, not allocated.** The member `power/` holds 64-bit Power's user-mode integers (Power ISA
2.07, big-endian, ELFv2) as data: forms, semantics, encodings, a legal table, a convention, and a generated level-1
table. There is no selection code in it, and no rule a person wrote (D3047). It exists to test the shared engine where AArch64 cannot: eight
condition fields that must be allocated, one comparison answering several questions, a rotate and a mask in one
instruction, and memory with its most significant byte first. What the engine cannot do yet is § The gaps, which is
what this page is for.

## How the machine is described

**A condition is a register (D2990).** Bank `cr` has 32 registers of one bit and eight of four, each field made of four of
the bits. `cmpd` writes a field, `crand` reads and writes bits, `isel` and `bt` read a bit. An `i1` is then held in a
condition bit, because that is the class one bit wide. Fields 2, 3 and 4 are kept across a call. The recording forms (`add.`)
write a class of one register, field 0.

**An instruction right at two widths has a second reading (D2991).** `add` adds doublewords, and its low word is the sum of
the low words. The engine wants a form at each width, so the word view repeats the form over the low halves, without an
encoding. **A mask is given as the number (D2992)** in a view of `rlwinm`, `rldicl` and `rldicr`, since the engine cannot work
out an immediate from two others. The instruction itself is described as the manual has it, by the bounds.

**r0 (D2993).** Where an instruction reads r0 as 0, its operand's class leaves r0 out, and the reading of 0 is a form of its
own: `li`, `lis`, and `isel` with a 0. The carry is a state of one bit; the count register is a class of one register
(D2994).

**How it is checked.** `verify_target` finds nothing. 3,371 instances, each operand at its boundaries and each split field bit
by bit, encode to the word `llvm-mc` writes and decode back (`tools/power-oracle`). The semantics are worked by hand from knowledge of the architecture, not checked against the manual, and no emulator has
confirmed them. Every rule passes the check, and selected code is run against the IR interpreter.

## The corpus

27 small functions (`corpus.sysl`), compiled by EMIT at -O2 as far as selected code, and by clang at -O2 with `-mcpu=pwr8
-mabi=elfv2 -fno-vectorize -fno-slp-vectorize -fno-unroll-loops` (`tools/power-corpus`). Instructions, the return
included. EMIT's count includes copies an allocator might remove. *Best* is the shortest I know, by hand.

| function | EMIT | clang | best | what is missing (§ The gaps) |
|---|---|---|---|---|
| three-way-branch | 8 | 5 | 5 | 1; clang also uses `isel` for the branches |
| three-way-select | 7 | 4 | 4 | 1, 2 |
| min-and-max | 6 | 5 | 5 | 2 |
| both-conditions | refused | 5 | 5 | 3 |
| either-condition | 7 | 5 | 5 | 2 |
| condition-as-a-number | refused | 6 | 4 | 4 |
| is-zero | refused | 3 | 3 | 4 |
| compare-with-a-constant | 5 | 3 | 3 | 2, 7 |
| add-and-test | 6 | 3 | 3 | 2, 7, 8 |
| bit-test | 6 | 3 | 3 | 2, 7, 8 |
| shift-by-a-constant | 2 | 2 | 2 | — |
| field-of-a-word | 2 | 2 | 2 | — |
| field-of-a-doubleword | 2 | 2 | 2 | — |
| clear-the-low-bits | 2 | 2 | 2 | — |
| insert-a-field | 2 | 3 | 2 | — |
| rotate | 2 | 2 | 2 | — |
| shift-by-a-register | 3 | 2 | 2 | 10 |
| a-wide-constant | 4 | 3 | 3 | 6 |
| add-a-wide-constant | 4 | 4 | 3 | 6 |
| and-not | 2 | 2 | 2 | 11 |
| subtract-from-a-constant | 2 | 2 | 2 | — |
| add-two-doublewords | refused | 4 | 4 | 12 |
| load-a-byte | 2 | 2 | 2 | — |
| load-and-extend | 2 | 2 | 2 | — |
| load-an-element | 4 | 3 | 3 | 14 |
| store-a-byte | 2 | 2 | 2 | — |
| sum-an-array | 18 | 11 | 11 | 2, 7, 14, 15 |

EMIT selects 23 of the 27, in 100 instructions where clang writes 74. Eleven are as short as clang's and `insert-a-field` is one shorter, with nobody having written a rule for
any of them. A narrow parameter or result carries the mark the C's type gives it (`zext` for `unsigned`). Without it an insertion is 3, since its answer has to be cleaned.

The first measurement selected 18, in 104 instructions to 60. Three more select and `and-not` is shorter because of what RISC-V needed from the shared engine: a match priced
by its whole tree (D2935), memory forms chosen by the bits moved (D2928), and constants found by running the rules backwards (D2929). Nothing in `power/` changed but its tests.
That made 21 functions, in 114 instructions to 69. Bit maps ([`bitmaps.md`](bitmaps.md)) made them 96, and two more select. Again nothing in `power/` changed but its tests, the marks in the corpus and a comment.

## The gaps

Each row's input is a test in `tests_gaps.sysl` unless it says otherwise. The last column holds `places.md` to the row as it
was first written.

| # | smallest input | today | the machine | the ability missing | does `places.md` cover it? |
|---|---|---|---|---|---|
| 1 | `cmp.slt %a, %b` and `cmp.sgt %a, %b` | two `cmpd` | one | a comparison is a value with several readings | **In part.** Setters and readers are separate rules there. It does not say two *IR* comparisons share a setter: that needs the setter keyed by its form and operands, and operands exchanged (§ One comparison) |
| 2 | `select (cmp.slt %a, %b), …` | `cmpd; crmove; isel` | `cmpd; isel` | a rule's answer, or the next step's operand, may be **part** of a result | **No.** A place is a whole register or state. It needs a place *part of a register* that costs nothing |
| 3 | `br.if (and %p, %q)` | refused | `crand; bt` | a branch on a condition already held in a register | **Yes**: a branch is a production from a condition, wherever it is kept |
| 4 | `ext.u i64, (cmp.slt …)` | refused | `mfocrf; rlwinm`, or `isel` of 1 and 0 | putting a condition in a general register | **In part.** It has `cset`, one instruction. Here the joining production is a **composition**, with constants of its own |
| 5 | `shl %a, 5`; `(%a >> 7) & 255`; `(%a << 7) \| (%a >> 25)`; an insertion | one `rlwinm` or `rlwimi`, since D3031 | the same | nothing now: bit maps ([`bitmaps.md`](bitmaps.md)). It was up to 9 instructions for a rotate | not as first written; its step 2 since |
| 6 | `i64 65536`; `i64 -1` | `li 1; rldic 16`; `li -1`, since D2929 | `lis`; `li -1` | `lis` as a constant form: its immediate is shifted, and only a form whose immediate is the constant is asked. So a wide constant can take one instruction too many | **Yes** for the search. The sign is a defect of today's constant forms, which read every constant as unsigned |
| 7 | `cmp.slt %a, 100` | `li; cmpd` | `cmpdi` | a comparison's rule tried with an immediate operand | **Not said.** It follows if setters are searched over each operand's `Immediate` as well as `Reg` |
| 8 | `%s = add …; cmp.eq %s, 0` | `add; li; subf.` | `add.` | one form giving a value and a condition on it, **in a fixed field** | **In part** ("Two results"). Not that the field is fixed, which ties two choices of allocation together |
| 9 | an `i32` result returned | nothing, since D3032 and D3040, where the instruction left zeros above | nothing | nothing now. The word's doubleword is remembered with what its instruction left there. A word nothing is known above is still cleaned, as the convention wants | `Reg(class, upper)` |
| 10 | `shl.poison %a, %n` | `sld`, since D3050 | `sld` | nothing now. The search had no entry for a shift whose count is promised, and the rule of the one that wraps masks it | **No.** It is not about places |
| 11 | `and %a, (not %b)` | `andc`, since D2935 | `andc` | nothing now. A rule's price left out the operands it leaves to be made, so `and` tied with `andc` and the first won | **Yes**: "the form's price and the costs of its operands" is this |
| 12 | `add.wrap` with `add.over.u`, then `add.carry` | refused | `addc; adde` | a carry between two operations | **Yes**, `State(units, p)` and "Two results" |
| 13 | `load i8`, then `ext.u i64`; `load i32`, then `ext.s i64`; `store i8` | `lbz`; `lwa`; `stb`, since D3033 | the same | nothing now: a load takes the extension its readers wish, and a store reads eight bits | not as first written |
| 14 | `load (ptr.add %p, %i)` | `add; ld` | `ldx`; `ldu` | an index in an address; a base that moves on | **Yes** for the index. The moved base is a second *result* of a load, and is not mentioned |
| 15 | a counted loop | `addi; cmpd; bne` | `bdnz` | a counter kept in a register that holds no other integer | **No.** It is a choice over a loop, in a place no arithmetic reads |
| 16 | `clz`, `popcnt`, `div`, `rem` | selected, since RISC-V asked for them | one instruction (a remainder, three) | nothing now: the derived rules existed, and the selector's own list left them out | not a matter of places |
| 17 | `and (not %p), %q` of two conditions | `crset; crxor; crand` | `crandc` | a `not` of a condition that folds into its reader | **Yes** for the price; conditions as truth tables give the `not` |
| 18 | any function | one form a width; 71 of the 238 forms are views or pseudo forms | one | a form is right at every width its low bits are | **Not said.** "The low n bits of `add` are `add` of the low n bits" is a fact of the vocabulary, provable once for each of its operations |

**Row 13 hid wrong code.** The shared selector took a form as wide as the value's *register*, so a byte's copy became `lwz; stw`: four bytes read and written where the
program moves one. It now asks for the value's own bits (D2928), and `power_a_byte_is_copied_as_one_byte` holds it.

## One comparison, several conditions

`cmpd` writes a field of four bits, and its semantics says each is a function of the same two operands. Three steps follow from that:

1. **The predicates of a form's result.** For a setter over operands `(a, b)`, run every reader's test of the field
   over the settings the setter can leave. Exactly three occur (less, greater, equal; the summary overflow is unknown), so
   each test is a set of those three. `le` is {less, equal}, and also "not greater", with nobody listing codes.
2. **A comparison in the IR is a demand** for "the set {less} of `compare.s(a, b)`". Exchanging the operands maps less
   to greater. So `slt a, b`, `sgt b, a` and `sge a, b` are three readings of one setter.
3. **The setter is hash-consed** like any pure value, by its form and operands. The second demand finds it made and costs only its reading,
   which for a bit of a register is nothing (gap 2).

## Allocating a condition

Treat a field as a register, and the allocator has nothing new to learn: a field conflicts with its bits by the parts the
description already lists. Four things are needed that no bank has asked for:

- **A copy or a spill of a field goes through a general register** (`mfocrf`, `mtocrf`), so its spill role is a composition. Making the
  comparison again is usually cheaper, and the operands say when it can be.
- **A result fixed to field 0** (`add.`) is worth taking only where field 0 is free from there to its last reader. The cost of
  a fixed register belongs to the form, as it does for a call's results.
- **Fields 2 to 4 for what lives across a call.** That rule holds already: they are in the bank's kept list.
- **`mfocrf` reads the field its immediate names**, so its semantics depends on the register chosen. The description has it for field 0
  alone. The missing ability is an immediate that *is* an operand's register number.

`places.md`'s ledger ("the flags hold one value") is the case of a class with one register. It should be stated so: with
several, the same bet is an ordinary question of pressure, and the ledger is what a class of one falls back on.

## Joining conditions or branching twice

`if (a && b)` is `cmp; cmp; crand; bt`, or `cmp; bf; cmp; bf`. The first may be taken only where the second comparison is safe
to make early. That is so for registers, and for a load only if it cannot trap. Then, with `c2` the price of the second
comparison and what feeds it, `j` of the joining instruction, `b` of a branch, `m` of a mispredicted one, `q` the
probability that the first test leaves the answer open, and `x1`, `x2`, `x12` the chances of mispredicting each branch:

> join when `c2 + j + x12·m  <  q·(c2 + b) + (x1 + q·x2)·m`

The target owes `m` and `j`. `crand` costs a cycle or a few, depending on the processor, and more where the bits share a
field. The program owes `q` and the `x`s, from its weights or from a guess by shape. The engine has `q` where a branch
carries weights and has neither `m` nor any `x`. `places.md` prices forms only, so a cover by its prices would always join.
It needs these two facts and the safety condition stated.

## Finding a rotate and a mask

Nobody should list the shifts and masks `rlwinm` can do. The ability is **bit placement**. Many operations only move bits: each bit of
the result is a known bit of an operand, a 0, or a copy of the sign. `shl`, `shr`, `rotl`, `and` with a constant, `or` of parts
that do not overlap, `trunc`, `ext` and `bswap` all have that form, and so does any composition of them. So:

1. compute each value's **map** (for each result bit, its source) by running its semantics once over symbolic bits. A chain of any
   length has one map, whatever its shape was;
2. compute each form's map as a function of its immediates in the same way;
3. match backwards: from the wanted map read off the rotation (the distance the bits moved, one number for all) and the mask
   (which bits are not 0), and ask the operand's codec for the fields, or for "none".

Two sources give `rlwimi`, `rldimi` and AArch64's `bfi` and `extr`; one gives `rlwinm`, `ubfx`, `ubfiz`, RISC-V's `slli` and Hexagon's
`extractu`; a sign gives `sbfx` and `extsw`; whole bytes give `lwbrx`.

**This is built** ([`bitmaps.md`](bitmaps.md), D3030–D3045). Step 3 needs no codec: the fields are read back from the form's own semantics, so `rlwinm`, `rldicl`, `rldicr`, `rldic`, `rlwimi` and `rldimi` are found as
their encodings have them. The views of D2992 stay for the rules that name a mask: the six shifts by a register, and one row of the level-1 table.

## What big-endian memory found

The IR once said that its memory was little-endian, and no field anywhere held a byte order. So `lwz` passed the checks as the
IR's `load i32`, which by the IR's own words was `lwbrx`; an `i128` lay in memory low half first; and an instruction word could
only be written least significant byte first. Now the module states its order (`memory big`, D3020), and `power` states its
machine's in one line of its description. A module of the other order is refused: "the module's memory is little-endian, and
power's is big-endian".

- **The checks refuse the wrong instruction.** `lbz` at offset 0 is the low byte of a stored word in little-endian memory
  only; here the check wants offset 3, and 7 for a doubleword. `lwbrx` as a plain `load i32` is refused, and `lwz` is right.
- **`lwbrx`, `stwbrx`, `ldbrx` and `stdbrx` are what a `bswap` beside an access selects** (D3026), as one instruction each. The
  legal table says which widths, and the shared selector does the rest. A `bswap` of a register is stored
  and loaded back through the frame, since the machine has no such instruction and the constants to write it out with cannot
  be made yet (gap 6); clang makes three rotates of it. `lhbrx` and `sthbrx` are described and not selected, since a halfword
  is held in a word by then, and goes through the frame as one.
- **An `i128` lies as ELFv2 says**: its high half at the lower address and in the lower register (D3024). A value narrower
  than its stack slot is at the slot's end.
- **A word's first byte is its most significant** (`Encoded.bytes(order)`, D3025).

## What the convention cannot say

ELFv2 splits a struct between the last registers and the stack, and counts an argument's stack slot past 32 bytes of header as if the registers' arguments
had slots. `abi.sysl` states what each becomes instead. A frame would also need a link
register that is no general register, which `FrameDesc` cannot name.

## Not done

Floating point, vectors, atomics (`lwarx`), the recording forms of products, counts, shifts and the 64-bit rotates, the
overflow-setting forms, `cmpb`, `mfocrf` and `mtocrf` of fields 1 to 7, and a branch's prediction hints are not described. There is no object file, allocation, frame or running program. 32-bit Power was left out (D2995).
