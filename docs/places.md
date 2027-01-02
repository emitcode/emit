# EMIT — places

**Status: a proposal (Claude, 2026-12-26; revised 2026-12-27 from what RISC-V, Hexagon and PowerPC found). Step 1 is built.** The direction is agreed (user, 2026-12-26), and so is
bringing in RISC-V beside it, early. The details are open to change until each step's decisions are in
[`decisions.md`](decisions.md) (D2900 on).

## In one paragraph

A description says what each instruction does, and the shared engine turns that into selection rules. But the engine
knows one place for a value, a register. An instruction that leaves its result in the flags, takes an operand extended,
or reads memory through a sum gives no rule, and a target writes code by hand for it. This page adds the missing notion:
a value has a **place**, every instruction form moves values between places, and selection finds the cheapest way to put
each value where it is wanted. The places and the rules between them are read from the description. A new target gets
them without writing any.

## The rule

**A target holds facts, never optimisations (user, 2026-12-26).** An optimisation written in a target's code is the trap LLVM is in, and staying
out of it is what EMIT is for. So:

- a target states what its instructions do and cost. Which to use, and when, is the engine's to work out;
- an opportunity found on one target is built as a general ability, and shown to work on a second target that shares no description with the first;
- where that proves impossible, the code stays in the target as a listed exception, with what was tried and why it failed;
- a test holds that list, [`exceptions.md`](exceptions.md), for every target. New selection code in a target fails it until the exception is written down (D2901).

The length of that list is the measure of this design. It starts at 3,317 lines, all AArch64's, and each step below has to shorten it.

## What prompted it

The founding aim is that a target is a fairly small description, and good code follows from the design. Measured at
`9157978`, in lines of sysl without tests:

| target | lines | selection |
|---|---|---|
| 48K | 1,745 | the shared selector |
| Bitty8 | 2,125 | the shared selector |
| AArch64 | 13,523 | its own selector |

AArch64 has more instructions, so it will always be the largest. But its selection is written by hand: `select.sysl`
(1,458), `rules.sysl` (730), and seven files that each add one improvement (1,461 together). On 2026-12-17 derived rules
made 25 % of the instructions selected (`optimizer.md` § Rules derived from instruction semantics).

The seven files hold sound ideas. What is wrong is where they are: a new target gets nothing from them. They have one
cause in common.

| file | what it does | the place it needs |
|---|---|---|
| `flags`, `carry` | reads a condition the flags still hold | the flags |
| `conds` | `a && b` as `cmp` and `ccmp` | the flags, on both sides of an instruction |
| `zero` | `tst`, `cbz`, `tbz` | the flags, or none: the branch itself |
| `extend` | an extension that costs nothing | a register whose upper bits are known |
| `pairs` | two accesses in one `ldp` or `stp` | none; a pass over any target's accesses |
| `labels` | moves a computation to the labels that want it | none; it knew nothing of AArch64, and is `backend/dispatch.sysl` now (D2900) |

And in `select.sysl`, `address` needs the place *an address* and `materialise` a search for constants.

## Places

| place | the value is | where the description says so |
|---|---|---|
| `Reg(class, upper)` | in a register, with what is known of the bits above it: `any`, `zero` or `sign` | the class: what a write does to the rest of the register |
| `State(units, p)` | predicate `p` of some units of the machine's state, for example "`n` differs from `v`" | `states`, and the semantics of the forms that read them |
| `Address(shape)` | the address of an access, not computed anywhere else | the memory forms' address terms |
| `Immediate(range)` | a constant inside the instruction | the operand's range or predicate |

A form whose semantics computes one place from others is a **production**. On AArch64:

| form | production |
|---|---|
| `add` | `Reg ← add(Reg, Reg)` |
| `add … uxtw` | `Reg ← add(Reg, ext.u(Reg))` |
| `cmp` | `State ← compare(Reg, Reg)` |
| `cset` | `Reg ← State` |
| `csel` | `Reg ← select(State, Reg, Reg)` |
| `ccmp` | `State ← select(State, compare(Reg, Reg), constant)` |
| `cbz` | `branch ← compare(Reg, 0)` |
| `ldr [x, w, sxtw 3]` | `Reg ← load(Address)`, `Address ← add(Reg, shl(ext.s(Reg), 3))` |

`ccmp`'s row is its semantics as `a64/semantics.sysl` already has it, word for word. Nothing about `&&` is stated:
`a && b` is `select(a, b, false)`, and the production covers it.

**A condition is a testable fact, wherever it is kept.** Machines keep it in different places: AArch64 in one set of flags, RISC-V in a whole
register, Hexagon in one of four predicates, and PowerPC in one bit of one of eight fields, whose other bits hold the other relations of the same
comparison. (Motorola's 88000 kept them so in an ordinary register. It is no target here, having neither a compiler to compare with nor an
emulator, but the notion should cover it on paper.) So `State(units, p)` is one case of "predicate `p` of some storage", and the storage may be a register that is
allocated like any other. If one of the four needs
code of its own in the engine, the notion is wrong.

Two kinds of production need no pattern, and join places: `cset` puts a condition in a register, and a comparison with 0
puts a register's condition in the flags. They are the price of having a value in the wrong place.

**What the level-1 table loses.** It pairs each flag setter with each reader today, so it grows with the product of the
two and cannot say a chain of three. With a place between them, setters and readers are separate rules, and chains of
any length are covered by what covers one link.

## How each is derived

**Predicates of a state.** The conditions a target can test are the distinct functions of the state's units that its
forms read. There are at most 2ⁿ settings of the units a predicate reads (16 for `nzcv`), so each is a truth table, found by running
the semantics. Two forms agree on a condition when the tables are equal, one condition inverts another when they are
complements, and the constant `ccmp` needs is the least setting a predicate holds for. AArch64's sixteen condition
codes are not named anywhere in the engine.

**What a comparison leaves.** For each form that sets the units and each predicate, which comparison of the operands is it?
The level-1 search answers this today for a setter and reader together (D1328): candidates run on sample inputs, and the
selection check judges what is left. The search stays, over setters alone, against every predicate.

**Which readers take which predicates.** `b.cond` takes any and `adc` takes the carry only. That is read from the
reader's semantics, so a borrow is never handed to an `adc`, which `carry.sysl` takes care of by hand.

**Upper bits.** What a form leaves above its result follows from its semantics and the class's write rule. An unsigned
extension of a value whose upper bits are `zero` is then a production that costs nothing. This is a fact about one instruction's
result, so a value that arrives from a call or a block parameter has `any`, unless the convention or every edge says otherwise.

**Addresses.** The engine already reads each memory form's address term and prices it (`Costs`, D2369). The change is that selection
emits from the same terms, with the extended and scaled index among them.

**Constants.** A constant is found by a search over the forms that need no register (`movz`, `movn`, `mov` of a bitmask; `lui` on RISC-V) and
those that change one register by an immediate (`movk`, `addi`, a shift). Each is run backwards: which register value would this
form need to give `v`? Depth is bounded, and answers are kept per constant.

**Two results.** `adds` gives a number and an overflow at once: a register and a state. Rules of one group say this already (D1322).
`add.flag`'s second result is then in the flags for whoever reads it.

## The flags hold one value

A register can be spilled. The flags hold one thing and most arithmetic overwrites them, so choosing the flags is a bet that
the reader comes in time. Three parts share the work:

1. **Selection chooses by cost**, as if the bet were won, where the reader is in the setter's block. Elsewhere it
   asks for a register.
2. **Emission keeps a ledger** for each block: which value and predicate each unit holds now, from each form's effects. It
   makes a comparison just before its reader. A reader finding its value in the ledger uses it. One finding it gone makes it again
   from the operands or tests the register, whichever costs less.
3. **The state verifier proves it** (D1181), as today: a use that does not find the value it was selected for is refused.

So a clobber can cost an instruction and never a right answer. `flags.sysl` and `carry.sysl` follow the same rule; this makes it the
engine's. Holding a condition over a block's edge is left out at first (§ Open).

## Selection

It stays what `optimizer.md` calls extraction, over a larger question:

> cost(value, place) = the least, over the value's alternatives and the productions into that place, of the form's price and the
> costs of its operands in the places it reads them.

- **Above `-O0`** this runs in the back session's graph. The second pass, which charges a value once however many read it (D2365),
  counts readings by place.
- **At `-O0`** there is no graph: each value has one alternative, and the same productions are tried on it.
- **The number of places is small.** A condition has two (a register, the flags), another integer a register or an address, and
  only an address's readers ask for the second. Costs are kept for the places someone asks for.

The selector's hand-kept orders of preference go: `better_first`, `on_flags` and `JOIN_MOST` in `conds.sysl` each approximate a
price the cover works out.

**A pass stays a pass where the choice is not about one value.** `ldp` joins two values with nothing between them in the graph. It becomes a shared
pass that asks the description which form makes two neighbouring accesses, with the same rule about what may lie between.

## What the first targets found

RISC-V, Hexagon and PowerPC were described with no selection code, compiled a corpus each, and listed what the shared engine could not do
([`riscv.md`](riscv.md), [`hexagon.md`](hexagon.md) and [`ppc.md`](ppc.md)). EMIT writes 111 instructions to clang's 95 over 32 of Hexagon's 43
functions, and 103 to 60 over 18 of PowerPC's 27. Of RISC-V's 17 functions four are as short as clang's, and none is refused.

**The first evidence for the idea.** Hexagon and PowerPC were measured before RISC-V's needs had been built into the shared engine, and again after. Hexagon's 121 became 111,
PowerPC's 104 became 103, and six functions refused before now compile. Neither description changed. One thing got worse and was mended: a constant nothing makes had
no price, so the rule that needed it looked cheapest (D2941).

A gap found on machines that share no description belongs to the engine. Those found on one are at the end. AArch64's column says who does the
work there today: a hand-written file is the same gap, paid for by hand.

Numbers are the rows of each page's table; RISC-V's are counted from its top.

| ability | RISC-V | Hexagon | PowerPC | AArch64 today | where it goes |
|---|---|---|---|---|---|
| what the bits above a value hold, and which bits a reader reads | 1–6 | 16 | 9, 13 | `extend` | bit maps, done |
| a comparison, sum or logic with a constant: one off, negated, or a bit's number | 7–9 | 4, 5 | 7 | `rules` | alternatives, bit maps |
| a shift, a rotate, a mask, a field: one instruction | 14 | 4, 17 | 5 | `extend`, and rows of `rules` | bit maps, done |
| constants by search | done (D2929); 11, 12 | 15 | 6 | `materialise` | constants |
| a price that counts the operands still to be made | done (D2935) | 1 | 11, 17 | hand-kept orders | the cover (§ Selection) |
| a branch or a joined condition on a condition where it is | done for registers (D2936) | 2 | 3 | `conds` | conditions |
| one comparison read several ways | — | — | 1, 2 | `flags` | conditions |
| a condition as a number | — | 6, 18 | 4 | `cset`, by hand | conditions |
| an access as wide as the bits it moves | done (D2928) | 16 | 13 | `rules` | addresses |
| an index in the address, and a base that moves on | 10 in part | 8, 10 | 14 | `address`; the moved base not at all | addresses |
| a result over one of its operands | — | 3 | 5 (`rlwimi`) | `movk` and `bfi`, by hand | tied results |
| a carry between two additions | — | — | 12 | `carry` | conditions |
| two values computed apart that meet (`select` from two `czero`, `abs` from `neg` and `max`) | 15, 16 | — | 4 | — | the level-1 search: `select` is found since D3047, `abs` is not |

**The first three rows are one ability, and the only one every target asks for.** On RV64 it is worth more than the rest of its table together, since
every `i32` pays. It was step 4 of this page's order, because on AArch64 it looked like a detail of `uxtw`. It became step 2, and is built: the gaps named in the first and third rows are closed on all three, but for a branch or a `select`
on one bit (Hexagon 17) and an amount known to be below 32 (the first of RISC-V's), which were not about maps.

**Four things change in the design.**

**1. A comparison is a value, and a condition is a reading of it.** PowerPC's `cmpd` answers three questions at once, and so does AArch64's `cmp`. The setter is
`compare(a, b)`, a pure value like any other and hash-consed like one. What it can leave behind is a few *outcomes*, found by running
every reader's test over every setting the setter can leave: less, equal and greater. A condition is a set of outcomes. `sge a, b` is {equal, greater}, `sgt b, a`
is {less} of the same setter, and a joined condition is `and` of two sets where the setter is one. So "one comparison read twice" and "negate the condition" and
"swap the operands" stop being three abilities. The reading costs nothing where the machine can test the setter's own storage,
and that storage may be **part of a register**, which is one more place.

**2. Moving bits is one ability.** `shl`, `shr`, `rotl`, `and` with a constant, `ext`, `trunc`, `bswap`, and `or` of parts that do not overlap
all say where each result bit comes from: a bit of an operand, a 0, or a copy of a sign. That is the value's **bit map**. A chain of any length has one map. Each form
that only moves bits has one too, as a function of its immediates. Selection matches the maps, not the shapes, and reads the immediates back from the wanted map.
`rlwinm`, `extractu`, `ubfx`, `sbfx`, `uxtw`, `bfi`, `extr` and `slli` are then found by one rule that names none of them.
And `upper`, in `Reg(class, upper)`, is the part of the map above the value, so upper bits are not a separate notion. The same question is asked from the
other end: a reader **demands** some bits, and a map that is right on those will do. `sb` demands eight, so the `and 255` before it goes; `sllw` demands five of its
amount; an unsigned comparison of two values extended the same way demands only that they were.

An operand that stands for two fields (a mask by its bounds) needs its codec to run both ways. That is a fact, and goes in the description.

[`bitmaps.md`](bitmaps.md) is this ability's design. It needs no codec: the immediates are read back from the form's own semantics.

**3. An identity is an alternative in the graph and not a pattern.** `x − 5` is `x + (−5)`, and `x < 10` is `x ≤ 9`. The e-graph already holds both
spellings, once the rule that makes the second is allowed in the back session. A form with an `Immediate(range)` then takes whichever fits, and needs no computed immediate.
Only the bit maps compute immediates.

Identities that say one operation in *others* are used before any program is seen: the level-1 search takes an entry it finds nothing for apart by them (D3047). A shift modulo the
width is a masked count and a shift, a remainder what a division leaves, a choice two halves ored. They are in `backend/…/identity.sysl`, name no target, and took the place of every
rule a person had written for PowerPC, Hexagon and RISC-V.

**4. A result may have to lie over an operand.** `insert`, `rlwimi`, `bfi`, `movk`, `memw(p++#4)` and every instruction under a predicate write a register they also read.
The production says so (`Reg = c ← select(P, add(Reg, Reg), Reg c)`), and its price has a copy added where `c` lives on. A pattern then needs as many
operands as the instruction has, where a node now holds three.

**Not about places, and first.** These are defects or omissions, found because a second machine asked. They need no design. Mended already: an access
chosen by its register's width (wrong code behind a refusal, D2928), arguments narrowed before all had arrived (D3001), operations with a derived rule
that the selector never asked for, a legal table without a byte access, which made compiling run past 20 GB (D3010), a word at an odd address read
by a form that traps there (Hexagon 13, D3011), and a byte order the IR called little-endian and nothing else stated, now a fact of the module that a
target must agree with (D3020). Left:

- a constant form is one whose immediate *is* the constant, so `lis`, which shifts it, is not one (PowerPC 6);
- one form, right at every width its low bits are. PowerPC repeats 71 of its 238 forms only to say so. "The low n bits of `add` are `add` of the low n
  bits" is a fact of the vocabulary, to be proved once for each operation.

**On one target only, and left until a second asks:** memory as the place of a result, an effect under a condition, the trip counter, and a
value in a pair of registers.

**What a price cannot say.** Joining two conditions or branching twice depends on how well each branch is predicted, and on whether the second comparison
may be made early. The cover prices instructions, so it would always join. The `||` chain that got slower with fewer instructions on AArch64 is this. The choice needs the price of a mispredicted
branch from the target and a probability from the program, and `ppc.md` gives the inequality. Until the engine has both, a join is made where the second side
costs less than the branch it removes, and never over a load.

## What stays a target's own

- its description, with prices, and its conventions, object format and frame hook;
- authored rules, for a key that derivation leaves open. Each is checked like a derived one and says why it is there;
- nothing else without a decision naming the reason.

Calls and atomics have their own shared code or need their own look, and floating point and vectors (`float.sysl`, `vector.sysl`, 1,102 lines)
need derivation to read those classes. The notion of a place holds there too: a scalar is lane 0 of a register, and a constant lane operand
is one more shape. They come after the integers, with their own design.

## The order of work

Each step ends with a hand-written file deleted. [`exceptions.md`](exceptions.md) says of each file what it does.

| step | what | goes |
|---|---|---|
| 1 | **done:** `labels` moved to shared code, unchanged (D2900); the list of exceptions, held by a test (D2901) | `labels` |
| 2 | **done for the shared selector** ([`bitmaps.md`](bitmaps.md), D3030–D3045): bit maps: what is known above a value, which bits a reader demands, fields and rotates; results over an operand | nothing yet: `extend` and the field rules are asked by AArch64's own selector, and go with step 7 (D3042) |
| 3 | designed in [`conditions.md`](conditions.md): predicates, setters and readers derived; the ledger; the checks | `flags`, `carry`, with step 7 |
| 4 | designed there too: conditions chosen by cost: chains, tests, branches | `conds`, `zero`, with step 7 |
| 5 | addresses, with the moved base and the width of the access; constants | `address`, `materialise` |
| 6 | the passes over machine code: neighbouring accesses, and a dispatch copied to the jumps that go to it (§ below) | `pairs`, and the copying in `encode` |
| 7 | AArch64's integers on the shared selector | most of `rules` and `select` |
| 8 | floating point and vectors, by their own design (§ What stays a target's own) | `float`, `vector` |
| 9 | calls by the shared `call_lower`, as the other targets' are; atomics, once the vocabulary says how an access is ordered | `calls`, `atomic`, and what is left of `select` |

**The copying of a dispatch** (D2456) was in no step: it is an optimisation written inside AArch64's encoder, found when the list was made. It is a copy of a block made after
allocation, so it belongs beside the pass that orders blocks, and needs of a target only which branch goes to a block by its address.

**What step 1 showed.** The pass needed three facts, and every target states them already: which branch goes to a block by its address, what an operation does beside its values, and
which results are born in a register of their own. On PowerPC it moves what it should with nothing but the first of them added. It cannot be used there yet, for no target but AArch64 selects a
computed branch. Three things are missing on all of them: a rule for `br.label` in the shared selector, a role for the address of a block, and, for a branch with no label among its operands, a number
of targets that is the function's to say (`desc_targets` counts the labels of the form). And where an ordinary addition writes the flags, as on Bitty8, the pass leaves it in the dispatch, since it moves
nothing that touches the machine's state.

Every step from 2 on is shown on AArch64 **and** on at least one of the three new targets, whose corpus must shorten. Before step 2 the three
descriptions land, with the defects above mended.

**The bar for each step.** Every program in `bench`, `conform` and cmit's tests is right at every level. Instructions run are no more than
before over `bench` as a whole at `-O0`, `-O1` and `-O2`, and any one program that gets worse is explained. The 48K's and Bitty8's code is no worse.
Compiling costs at most 3 % more instructions per step. A step that misses keeps the hand-written file, and says why.

## The targets it is built against

An engine built against one processor takes its shape, whatever the intention. So more come in, chosen for what they
test and not for who would use them.

**RISC-V, now, beside step 1.** It is as current as AArch64 and opposite in style: no flags, so a comparison is a register or the branch itself;
few fused instructions; constants in two halves. Its extensions are features of the description, each optional: a base that is
only integers, then `m`, `a`, `f`, `d`, `c`, and `zba`, `zbb`, `zbs` and `zicond`, which put some fused instructions back. The same program
compiled with and without `zba` shows whether rules really follow the description: `sh2add` must appear, and nothing outside the
description may change for it. Its description needs nothing from this page, so it starts first, and what it cannot get
from the shared selector as it is today is recorded before any step changes it.

**Hexagon, now.** Qualcomm's signal processor gives the same kinds of opportunity as AArch64 by other means, and no line of description could be shared. So
whatever the engine does well on both, it does from the idea and not from the form:

| the opportunity | AArch64 | Hexagon |
|---|---|---|
| keep a condition out of the registers | one set of flags, and sixteen codes that read it | four predicate registers; a comparison names its relation and the predicate it writes |
| join conditions | `ccmp` | comparisons and logic on predicates |
| avoid a branch | `csel` | nearly any instruction runs under a predicate |
| fold an operand | a shift or an extension of the second register | shift and add, into a third register or the result itself |
| multiply and add | `madd`, four registers | adds into the register it writes |
| build a constant | `movz` and `movk`, 16 bits in place | any instruction with a constant can take 32 bits, for 4 more bytes |
| address an array | base and a scaled index | the same, and a base that moves on after the access |
| load neighbours at once | `ldp`, any two registers | two registers that follow each other |

Several rows ask more than AArch64 does: predicates are a small class of registers that must be allocated, and neighbouring registers and a result over an
operand bind the allocator. clang compiles for it, so the code can be compared. Instructions are written one to a packet, and counted, since filling packets is a scheduler's work.

**PowerPC, now.** Eight condition fields where AArch64 has one set of flags. A comparison writes less, greater and equal at once into the field it names, so one
answers several questions, and conditions are allocated. There are instructions that combine single conditions, `rlwinm` (a rotate and a mask in one), accesses that move their
base, and big-endian memory. clang compiles for it and QEMU runs it.

**An invented machine, when these leave a question open (user, 2026-12-26).** It was to come first, with predicates and most of the table above, until Hexagon turned out to have
them and a compiler to compare with. What only an invented one gives is properties **drawn at random**: more or fewer predicates, registers and fused
operands. The engine is then tested over machines nobody has thought of, as the fuzzer tests it over programs. It needs no assembler, since the simulator
comes from its semantics.

**The result to publish** for RISC-V, Hexagon and PowerPC: the size of the description, the number of authored rules and hooks, and its code beside clang's
on the first day.

## What would show this to be wrong

- **Step 2 or 3 needs AArch64 facts in shared code.** Then places are the wrong cut, and it is known after the first real steps.
- **The search for what setters leave is too slow or finds too little.** Its table is generated ahead of time and checked in, as level 1's is, so slowness
  costs the developer and not the compilation. Too little means authored rules, and their number is the measure.
- **The cover costs too much compile time.** The bound above stops the step.
- **The bet on the flags is lost often.** The ledger counts bets won and lost, and the bench table shows both.

## Alternatives

- **Go on by hand.** Good AArch64 code soonest, and each target starts again. This is LLVM's position: patterns in TableGen,
  with C++ beside them for what patterns cannot say.
- **More fused rules at level 1.** Fits what is built, but a chain of comparisons has no bound and the table grows as a product.
- **Improve the machine code after selection**, with a peephole pass or a search. It sees only what selection left, and each peephole is
  a special case. It is worth having later, for what no
  local rule finds.
- **Choose instructions, registers and order together**, by constraint solving, as Unison does. The best code of all of these, at compile times far from
  what D6 promises.

## Prior art

Places are what tree-pattern selectors call *nonterminals*: Aho and Johnson's dynamic programming, then BURS and Fraser, Hanson and Proebsting's `iburg`, where a condition-code
nonterminal is a known technique. Koes and Goldstein's NOLTIS (2008) covers graphs instead of trees nearly as well as an exact solver. Dias and Ramsey (2010)
derive a selector from a machine description, and Buchwald and others (2018) synthesize selection rules from instructions' semantics.

What is put together here: the nonterminals themselves come from the semantics, where those systems have them written by a
person. The cover runs over an e-graph's alternatives, and each rule is checked against the semantics it came from. I know of no production compiler that does all
three, but I have not searched the literature for this page.

## Open

- **Conditions over a block's edge.** A comparison whose readers are in two blocks is made twice, or kept in a register. A successor with one
  predecessor could inherit the ledger.
- **Order within a block.** Moving an unrelated `adds` from between a comparison and its reader would win some bets. That belongs to a scheduler,
  which would read the same effects.
- **What the 48K and Bitty8 gain.** Both have flags, and the shared selector uses them only for a comparison read by one branch. Step 3
  should improve their code with no work in either target.
