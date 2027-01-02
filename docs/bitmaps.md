# EMIT — bit maps

**Status: step 2 of [`places.md`](places.md), built for the targets of the shared selector (Claude, 2026-12-27, D3030–D3045). AArch64 has not got it yet. The design was written
before the code, and § As built says what differs.**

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
target's table of movers is made. That is done from several base points, since a form may be like one thing in one part of what an immediate takes and like another in the next: a mask
whose end is before its start is a hole. Selection then solves for the immediates, one after another, from the wanted map's features.

**The solution is a guess, and is proved each time.** The form's map is computed again at the immediates read back, and compared with the wanted map on the bits that are
demanded. So a feature fitted wrongly can lose an instruction and never make a wrong one. A test walks every mover of every target over its
immediates and holds the map to the semantics, on each input bit alone and on random inputs, as derived rules are held.

**Don't-cares.** Where some bits are not demanded, more than one map will do. The wanted map is tried as it is, and with its masks grown over the undemanded bits to the ends of the
word, which is how a plain shift is found for a field at the top.

**Two in a row (D3038).** A machine without a field instruction uses two shifts. The last form is chosen by the features that do not depend on the first (which bits come out 0, which are
copies), run backwards to the partial map it needs of its operand, and the first form is matched to that. Longer chains are not tried.
The answer is kept by map, so a program that extends a thousand bytes searches once.

### The table of movers (D3061)

Trying the immediates takes hundreds of maps a form, and the answer is the same every time: it hangs on the form's own description. So what is found is kept as
a table in each target, `movers.sysl`, one line a mover, and a compiler that starts reads the lines instead of searching: for Power 2.6 million instructions in place of 53.

```
PExtsw(false) d
HExt(false) d := w: to0 = 63 + w, gap-from0 = 0 + w; o: by0 = 0 - o, top-by0 = 0 - o
RShI(HSrai) d := amount: by0 = 0 - amount, top-by0 = 0 - amount, to0 = 63 - amount, gap-from0 = 0 - amount, copies0 = 0 - amount
RAluI(IAndi) d := imm: moved0 = imm << 0
RAddiw d := imm: 0
```

A line names a form and the register it writes. After `:=` is each immediate, in the order they are read, with the ways it is read from a map. Hexagon's `extractu` takes `w` bits from
bit `o`, so the last bit it moves comes to `w − 1`, which modulo 64 is `63 + w`. Other forms of the line:

| text | meaning |
|---|---|
| `to0 = 31 - mb` | a feature, here where the moved bits of source 0 end, is this, modulo 64. Solved for `mb` |
| `to0 = 63 + w + o` | the same, with `o` read before it |
| `moved0 = imm << 16` | the immediate is these bits of the map, shifted |
| `imm: 0` | the form moves bits at that number alone |
| `… \| …` | the form is like one thing in one part of what its immediates take, and like another in the next |

| feature | of source 0; source 1 has the same with a `1` |
|---|---|
| `by0`, `top-by0` | how far its lowest and its highest moved bit moved |
| `from0`, `to0` | where its moved bits start and end |
| `gap-from0`, `gap-to0` | where the bits it does not move start and end |
| `bit0`, `copies0` | the bit it copies, and where the copies start |
| `moved0`, `kept0` | the bits it moves and those it does not, as numbers |
| `flip-from`, `flip-to`, `flip` | of the whole map, where the bits turned over start and end, and those bits as a number |

**Only what the trials find is in it.** The registers, their widths, what each immediate takes and the price are in the description, and are read there. So is the map of a form with no
immediate. A table can therefore be behind its description in one thing only. Where that makes a line say what cannot be (a form, a register or an immediate that is not there, a number the immediate does not take, a
line out of the forms' order, which decides between two movers of one cost) it is refused by name, and the target does not start. Where it does not, a guess is wrong, and a guess is proved each time
it is used. What a table can lose silently is a form that moves bits and has no line, so each target's `tests_movers.sysl` searches again and compares: the text, and then each field of each
mover. `tools/derive-search -- movers <target> <file>` writes the table again.

**Optional features.** A form is what it is whichever others the machine has. RISC-V has one table a width, made with every extension, and a feature set reads the lines of the forms it has. A test
compares it with a search for all 64 sets at both widths.

**It is derived data.** It says what the instructions do, in numbers read off their semantics. Nobody chose a line of it, and there is no optimisation in it.

The selector of AArch64 is its own and the 48K has none yet, so neither has a table: nothing would read it.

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
highest demanded bit, a shift by a register the low bits of the amount, or all of it where the amount is promised to be under the
width and one of the target's rules trusts that (D3050). A block parameter met on a back edge before its readers demands everything.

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

A register wider than its value (Power's words in doublewords) keeps both names: the wide register with its facts, and the word (D3040). An extension reads the wide one.

## Where it stops

- **Poison.** A demand never makes a value more poisonous. The machine's registers have no poison, and every map here is computed on what the registers
  hold. An IR `shl.poison` whose amount is demanded in its low bits only is a shift by those bits, which is right wherever the IR defines it.
- **`freeze`** answers its operand, so it is looked through. Two readers of one `freeze` read one register, as nothing is computed twice from an unspecified value.
- **An `i1`** is exactly 0 or 1 in its register (D1325). Every bit of the register is demanded, whatever the readers read.
- **A value with several readers** is selected once, for all of them, so its demand is their union, and a chain is cut there. So nothing is ever made that nobody reads, and there is
  nothing to sweep (D3041).
- **Another block.** A chain is followed inside one block. Past that a live range would grow where nothing prices it.
- **A `volatile` or atomic access** is left as it is, but for how it extends.
- **Wider than 64 bits** nothing is claimed.

## What makes it cheap

- Demand is one pass and a word a value.
- A map is a small fixed-size value, and each operation on it a few word operations.
- Facts are asked only by an extension that would otherwise cost an instruction, and kept.
- A mover is tried only on an operation that moves bits, and solves for its immediates instead of trying them.
- Everything that depends on the target alone is computed once, with its rules. How each form's immediates are read is computed before that, and kept as a table (D3061).

## What would show it to be wrong

- **A target needs a mover named**, or a hint in its description. Then features are the wrong way to read a map.
- **Many wins are lost between the prediction and the check.** Then facts belong in the graph, not after it.
- **The contract on block parameters makes loops longer.** Then it needs frequencies, or the inference it avoids.
- **`extend.sysl` cannot go** once AArch64's integers select this way (step 7). Then an operand extended by its reader is not the pattern this page takes it for.
- **Compile cost over 3 %.**

## As built

`bitmap.sysl` is the map, `known.sysl` the facts, `movers.sysl` the forms, `mover_table.sysl` their tables, `demand.sysl` the demands and `select_bits.sysl` the selector's part of it. No form and no target is named in
them, and no description was changed for them.

| target | movers found | maps checked against the semantics | maps asked back |
|---|---|---|---|
| RISC-V, every extension | 22 | 728 | 726 |
| Power | 34 | 83,030 | 81,974 |
| Hexagon | 35 | 4,219 | 3,961 |
| Bitty8 | 10 | 22 | 20 |

Every map asked for was read back, but for three of Hexagon's, whose immediate is a number added to the sign alone, and one kind of Power's: `rlwinm` rotates a word written twice, and with a mask that wraps and has no hole both copies come out whole. Nobody asks for a
register holding a word twice, and the low half of that map, which is a rotate of a word, is found.

**What differs from the design:**

- A value with several readers is not looked through (D3041).
- A field may be extended with no shift: `(v ^ top) − top`. That sum carries, and is a map all the same, so the map of a sum knows it. Hexagon's `extract` is described that way.
- A rule and a mover of one price: the rule is taken. A rule that also leaves the extension some reader wants is taken before one that does not.

**Two mistakes it found.** A receiver that goes by a mark is only right if every sender does. RV64 extends every word by its sign, one marked `zext` too, so the marking covers those as well
(D3035). And the shared selector extended a word that is a class of its own by zeros where the signature said `sext`, on Power and Bitty8. It goes by the mark now (D3045). Functions made at random showed both.

**Three questions the design had to answer:**

1. *Does a fact outlive the allocator?* A spill, a reload and a copy move a value at the width of its class. So a fact is claimed only of the bits the class's own forms in those roles
   keep, read from their semantics (`kept_bits`, D3043), and a fact about more is the wide register's behind the value (D3040). Rematerialisation runs the same instruction again.
   Bitty8 is the one target of this selector that allocates: a value whose extension was left out is kept across a call there, and is spilled and loaded back whole.
   RISC-V with its spills made word stores and its reloads `lwu` is the case where a class loses bits. Selected for that description the extension stays, and code selected
   for the real one is shown wrong by the check, which passes each value of such a class through the moves.
2. *Would a fact claimed without cause be seen?* The check fills with noise every bit nobody was promised: above an unmarked parameter, and in any
   register the bits that no reader asked for and nothing was left out for (D3044). It also holds the bits above a result to its mark, zeros where it has none. Each target runs functions made at random of masks, shifts, extensions, sums
   and joins this way. A function that calls is not run by the check, which has no callee to run. A call's result gets its facts from its mark by the same function as a parameter, and the code selected after calls
   of each mark is held as text.
3. *Is a rule that is right on its low bits proved so?* By the check of a derived rule, with only those bits compared (D3036). Given words, the wide forms of these are refused by it, each by a
   test: both right shifts, both quotients and remainders, the four minima and maxima, both high products, both rotates, and the counts of leading zeros, trailing zeros and ones.
   Sums, differences, products, the three bitwise operations and the left shift pass.

**What it gave**, and what is left, is in the tables of [`riscv.md`](riscv.md), [`power.md`](power.md) and [`hexagon.md`](hexagon.md).

**Memory's order.** A map is of a register's bits, and a load or a store is never read through, so no map depends on the byte order. What an access does with the order is said by its form (D3022, D3026).
A `bswap` in a register is a map like any other. One folded into its load or its store has been made by then, and what is asked of a load's extension is asked of forms that swap nothing.

## AArch64

It has its own selector, which asks none of this, so `a64/extend.sysl` stands as it was (D3042). The parts below the selector need nothing new: its forms carry semantics, so
17 movers are found (`movk`, `mvn`, the shifts by a constant, `ubfx`, `sbfx` and `rev`), their 10,638 maps are the ones their semantics makes, and all but four are read back. `bfi` and `extr` are not
described. What is missing is the selector that asks. By what the file does:

| `extend.sysl` | what takes it over |
|---|---|
| an unsigned extension of what a `w` instruction wrote (`upper_clear`) | the facts of the wide register behind the value (D3040). A64's descriptions write a `w` result as 32 bits of class `W`, so the form must say what it leaves above, as Power's do with their 64-bit results |
| `sbfx` of a shift left and back (`sign_shifts`, `sign_extension`) | a mover, found |
| a load that extends for its one reader (`load_signed`, `read_by_another`) | the reader's wish, as the other targets' loads do it |
| an extended and shifted operand of `add`, `sub`, `cmp` (`extended`, `shifted_left`) | derived rules already cover the patterns. What is missing is that the price sees that an extension is free anyhow, which `expected` does |
| an index that an address extends and scales (`scaled_apart`) | address shapes with an index: step 5 |
| a shifted operand (`shifted_operand`) | derived rules |
| the source locations of what was folded (`loaded_as`) | the shared selector joins them already |

The field rules of `rules.sysl` (`ubfx`, `sbfx`) are movers of one source. All of this is asked by `DSel`, so it comes to A64 when its integers are selected by it, which is
step 7, with step 5 before it for the addresses. Asking for it from the present selector would take an adapter inside the target.
