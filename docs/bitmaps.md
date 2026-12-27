# EMIT — bit maps

**Status: the design of step 2 of [`places.md`](places.md) (Claude, 2026-12-27, D3030–D3042). It was written before the code. § As built says
what differs.**

## In one paragraph

Many operations only move bits. Each bit of the result is a known bit of an operand, a 0, a 1, or a copy of a sign. That is the value's **bit map**, and
a chain of such operations has one map however long it is. Three questions the engine cannot answer today are one question about maps. What is known
above a value: does this map, over this register, change anything? What does a reader demand: on which bits must two maps agree? Which form
makes a map: for which immediates is the form's own map the wanted one? So `rlwinm`, `extractu`, `slli`, `ubfx` and `insert` are found with no
instruction named, and an extension that says nothing costs nothing.

## The map (D3030)

A map of `w` bits, up to 64, is a few **pieces** and a **flip**:

> value = (piece₁ | piece₂ | …) ^ flip

- a piece **moves** bits of one source: `rotl(source, r) & mask`;
- or it **copies** one: bit `b` of the source, in every bit of `mask`;
- the masks of the pieces have no bit in common. A bit in no piece is 0, or 1 where `flip` has it. A moved bit under `flip` is inverted.

`flip` makes a constant a map with no piece, `or` with a constant a mask and a flip, and `not` a flip. Two maps agree on some bits when every one of
those bits has the same source bit and the same flip. A copy and a move agree where they read the same source bit, so there is no one right spelling to
keep to.

| operation | on a map |
|---|---|
| `shl`, `shr.u`, `rotl`, `rotr` by a constant | rotations, masks and flip move |
| `shr.s` by a constant, `ext.s` | the top bit's source, copied |
| `ext.u`, `trunc`, `and` with a constant | masks and flip cut |
| `or`, `xor`, `add` with a constant or of two maps | joined, where no bit is taken by both |
| `not`, `xor` with a constant | flip |
| `bswap` | a piece a byte |
| `cmp` of a map with 0, where one bit of it can be set | that bit, or its inverse |

Anything else is a **source**: the map stops there, at a register.

## A form's map (D3031)

A form's semantics is run once over maps instead of numbers, with the immediates at given numbers. Each register it reads is a source. Steps over
constants alone are computed, so a mask made by `63 − sh` and a `select` on whether the bounds cross needs nothing special. If the value written is a map, the form is a **mover**.
No description says which forms move bits, and none has to be changed.

**Reading the immediates back.** The wanted map is known and the immediates are not. A map has a few **features**, each one a number: how far a piece
moved, where its mask starts and ends, which bit it copies, where the flipped bit is, and the masks themselves. In every mover, each
immediate shifts some feature by one step a step, or *is* a mask. Which ones is found by running the semantics at a base point and one step along each immediate, when the
target's rules are made. Selection then solves for the immediates, one after another, from the wanted map's features.

**The solution is a guess, and is proved each time.** The form's map is computed again at the immediates read back, and compared with the wanted map on the bits that are
demanded. So a feature fitted wrongly can lose an instruction and never make a wrong one. A test walks every mover of every target over its
immediates and holds the map to the semantics, on each input bit alone and on random inputs, as derived rules are held.

**Don't-cares.** Where some bits are not demanded, more than one map will do. The wanted map is tried as it is, and with its masks grown over the undemanded bits to the ends of the
word, which is how a plain shift is found for a field at the top.

**Two in a row (D3038).** A machine without a field instruction uses two shifts. The last form is chosen by the features that do not depend on the first (which bits come out 0, which are
copies), run backwards to the partial map it needs of its operand, and the first form is matched to that. Longer chains are not tried.
The answer is kept by map, so a program that extends a thousand bytes searches once.

## What is known of a register (D3032)

Known bits and signed ranges, by the optimiser's transfer functions (`opt/facts.sysl`), run over **the semantics of the instruction that wrote the register**. "Extended by its sign from `n` bits" is
a range, and "zeros above bit `n`" is known bits.

The facts are the register's and never the IR value's. After promotion the IR says nothing of the bits above, and the selector may have put something else there. So a fact
is asked of selected code, on demand, and kept. Before the operand is selected its facts are only predicted, to give a price. They are asked again of the instruction written before
anything is left out. A wrong prediction therefore costs an instruction.

An extension is free where its map over the register agrees with the register itself on the demanded bits, given the facts. That one test replaces "is it a load that already extended", "is it a
count", and "is it a word operation".

**Where a register came from:**

| from | known |
|---|---|
| an instruction | what its semantics leaves |
| a parameter, or a call's result | what the signature marks: `sext`, `zext`, and `… from iN` (D98). Unmarked, nothing |
| a target whose convention extends one width always (`crosses_signed`, D2926) | the signature is marked before legalisation, so the row above covers it (D3035) |
| a block parameter | the contract its edges keep |

**A fact must outlive the allocator (D3043).** After selection a value may be spilled, reloaded, copied or made again, and each of those moves it at the width of its **class**. A word class
spilled by a word store comes back with whatever the word load puts above. So a fact is claimed only of the bits that the class's own copy, spill and reload all keep, as their semantics say
through the description's roles (`kept_bits`). A fact about more than that belongs to a value of a wider class, and the selector holds one: the wide register is remembered beside its low part (D3040). Making a value again
runs the same instruction, so it keeps what that instruction left.

**A block parameter has a contract, not an inference (D3034).** Its upper bits are unspecified, so the engine may *choose* them. If a reader wants the parameter
extended, and no reader looks at the bits above, the parameter is declared to arrive extended, and every edge passes its argument so. An edge whose argument is extended
already pays nothing. This needs no fixed point over loops, and cannot be wrong on one edge only, since each edge makes it true. It is done where the edges that would pay are fewer
than the readers that gain.

## What a reader demands (D3033)

One pass backwards over the function gives each value the bits its readers read: a store its width, a truncation what is demanded of it, `and` with a constant the bits it keeps, an addition everything below the
highest demanded bit, a shift by a register the low bits of the amount. A block parameter met on a back edge before its readers demands everything.

It is used three ways:

- a value whose map is its source on the demanded bits **is** its source: the `and 255` before `sb` goes;
- a rule's operand is read through what changes no bit the rule reads;
- **a rule that is right only on the low `n` bits will do** where no more are demanded (D3036). `addw` is `sext(add32)`, so it is an `add` for a reader of 32 bits, and leaves its
  result extended at no price. Where the two cost the same, the one that leaves what some reader wants is taken.

That a rule is right on its low `n` bits is a claim about the rule. It is proved as every derived rule is, by running it against the IR, with only those bits compared: the pattern checked is the
truncation of the operation to `n` bits. The form of the claim does most of the work: a narrow rule is `ext(op)`, so on the low bits it is `op` itself. What it must never be read as is the wide operation *of
unextended operands*: a right shift, a division, a remainder, a comparison, a minimum or maximum, a high product and a count of zeros or ones all let bits above `n` into the answer below it. The check refuses each of
them.

And one identity: a comparison of two values extended alike demands only *that* they were (D3037). `ult(zext a, zext b)` is `ult(sext a, sext b)`, since extending by the sign
keeps an unsigned order. So the comparison takes whichever extension both registers have. `eq` takes any.

## In the price (D2935)

An operation's price is the least over: a pattern rule, a mover over any place its map can be cut, and its source where the map changes nothing. Each adds what its operands still cost. A cut is
between two operations of the chain, so a map over `x`, over `shr x`, and over the whole chain are all tried. Where prices are equal the source comes first, then a pattern, then a mover.

A result over one of its operands (`insert`, `rlwimi`) is a mover of two registers, one of which is also written. Descriptions already say so and
allocation keeps the tie, so nothing is added but one instruction where the operand lives on (D3039).

A register wider than its value (PowerPC's words in doublewords) keeps both names: the wide register with its facts, and the word (D3040). An extension reads the wide one.

## Where it stops

- **Poison.** A demand never makes a value more poisonous. The machine's registers have no poison, and every map here is computed on what the registers
  hold. An IR `shl.poison` whose amount is demanded in its low bits only is a shift by those bits, which is right wherever the IR defines it.
- **`freeze`** answers its operand, so it is looked through. Two readers of one `freeze` read one register, as nothing is computed twice from an unspecified value.
- **An `i1`** is exactly 0 or 1 in its register (D1325). Every bit of the register is demanded, whatever the readers read.
- **A value with several readers** is selected once, for all of them, so its demand is their union. A reader may still look through it to its source: the
  value is made in any case, and the reader then costs what it costs over the source. If in the end nobody reads it, it is swept (D3041).
- **Another block.** A chain is followed inside one block. Past that a live range would grow where nothing prices it.
- **A `volatile` or atomic access** is left as it is, but for how it extends.
- **Wider than 64 bits** nothing is claimed.

## What makes it cheap

- Demand is one pass and a word a value.
- A map is a small fixed-size value, and each operation on it a few word operations.
- Facts are asked only by an extension that would otherwise cost an instruction, and kept.
- A mover is tried only on an operation that moves bits, and solves for its immediates instead of trying them.
- Everything that depends on the target alone is computed with its rules.

## What would show it to be wrong

- **A target needs a mover named**, or a hint in its description. Then features are the wrong way to read a map.
- **Many wins are lost between the prediction and the check.** Then facts belong in the graph, not after it.
- **The contract on block parameters makes loops longer.** Then it needs frequencies, or the inference it avoids.
- **`extend.sysl` cannot go** once AArch64's integers select this way (step 7). Then an operand extended by its reader is not the pattern this page takes it for.
- **Compile cost over 3 %.**

## AArch64

It has its own selector, which asks none of this. What it still needs is at the end of this page once the three data-only targets are done.
