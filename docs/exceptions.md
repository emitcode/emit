# EMIT — the exceptions

**A target holds facts, never optimisations** ([`places.md`](places.md) § The rule). This page is the list of what does not follow that yet. Its
length is the measure of the design, and each step of places.md has to shorten it.

The tables are read by a test (`driver/…/tests_exceptions.sysl`), which holds them to the code. New code of this kind in a target is red until
it is written here, and so is a row whose code is gone. **Decided (Claude, 2026-12-27, D2901–D2904).**

## How code is recognised

By what it can reach, and not by its file or its name. To choose code or to improve it, a definition needs a piece of a program or a rule of
selection. So a definition of a target **handles** a program when

- it names one of the types a program or a rule is made of: `Func`, `Function`, `InstId`, `BlockId`, `ValueId`, `Body`, `AsmCode`, `Pick`, `MPat`,
  `Derived`, `Patterns`;
- or a type of the target's own that is made of one, however deep, as AArch64's `Selector` is;
- or it walks into a program: `.insts`, `.inst_at`, `.blocks`, `.block_at`, `.values`, `.value_at`, `.regions`, `.region_at`, `.funcs`, `.func_at`.

A description needs none of these: the files of facts of all six targets hold no such definition, without one of them having been changed for the test. So one that
appears there is seen, whatever it is called.

A line is a line of code: comments, blank lines, imports and `end` lines don't count. A file that is an exception is counted whole, with the
helpers and tables that serve it. In any other file only the definitions that handle a program are counted.

**What the test does not see:** a rule of a person's put by hand into a generated level-1 table, which the test beside each table finds by searching again; a price that is not
the machine's; and a definition that works on the pieces of one instruction's encoding.

**What a tool derives is not an exception.** The level-1 tables (`level1.sysl`) and the tables of movers (`movers.sysl`, D3061) are in the targets' folders and counted under *all*. Both are
worked out from the descriptions alone, and a test beside each works them out again. A table of movers holds no choice at all: it says how the immediates of each
form that moves bits are read back from what the form does.

## When the test is red

1. Ask first whether the thing can be a fact of the description and a general ability in shared code. That is the rule, and nearly always the answer.
2. If that was tried and failed, add the row, with what was tried and why it failed, and a decision in [`decisions.md`](decisions.md).
3. If a fix made an exception longer, write the new number, and say in the commit why the fix could not be made in shared code.
4. If the code became shorter, write the smaller number.

## The measure

Lines of code without tests.

| target | all | exceptions | rules a person wrote | handled for another reason |
|---|---|---|---|---|
| `a64` | 8497 | 3445 | 0 | 1143 |
| `k48` | 1174 | 0 | 0 | 0 |
| `b8` | 1409 | 0 | 0 | 53 |
| `power` | 1306 | 0 | 0 | 44 |
| `hex` | 1322 | 0 | 0 | 24 |
| `rv` | 1077 | 0 | 0 | 16 |

## The exceptions

All of them are AArch64's, in files older than the rule, so nothing else was tried first. The last column says which step of
[`places.md`](places.md) § The order of work takes the code out.

| code | lines | what it does | what takes it out |
|---|---|---|---|
| `a64/select.sysl` | 1001 | the selector: which operation waits for its reader, addresses folded into accesses, constants made of `movz` and `movk`, comparisons shared, a difference and its borrow by one `subs` (D3073), and what the convention refuses | step 3 takes the sharing of flags, step 5 `address` and `materialise`, step 7 the rest |
| `a64/rules.sysl` | 513 | a rule written by hand for each operation: arithmetic, a value and its questions by one instruction (D3073), fields and shifts, extensions, selects, branches, loads and stores | step 5 the accesses, step 7 the rest, the fields among it (D3042) |
| `a64/conds.sysl` | 183 | comparisons joined by *and* and *or*, as `cmp` and `ccmp` | step 4 |
| `a64/zero.sysl` | 135 | comparisons with 0 as `tst`, `cbz` and `tbz` | step 4 |
| `a64/extend.sysl` | 136 | extensions that cost nothing: in the operand that reads them, in the load, or already done by a `w` instruction | step 7: step 2 built the ability in the shared selector, which this one cannot ask (D3042) |
| `a64/flags.sysl` | 50 | a condition read from the flags that still hold it | step 3 |
| `a64/carry.sysl` | 161 | `adc` and `sbc` reading the carry the link below left | step 3 |
| `a64/pairs.sysl` | 106 | two accesses of neighbouring bytes as one `ldp` or `stp` | step 6 |
| `a64/encode.sysl`: `is_dispatch`, `Dispatch`, `dispatch_of`, `copies`, `jump_pieces`, `cond_pieces` | 37 | each jump to a dispatch given the dispatch's own code (D2456), as the function is encoded | step 6: it is a copy of a block made after allocation, and needs only which branch goes to an address and what a block weighs |
| `a64/float.sysl` | 166 | selection of scalar floating point | step 8: derivation does not read these classes yet |
| `a64/vector.sysl` | 524 | selection of vectors: constants, lanes read in place, by-element products, accumulations | step 8 |
| `a64/calls.sysl` | 322 | entry, calls, returns, `copy` and `fill` | step 9: the other targets' calls are the shared `call_lower`'s already |
| `a64/atomic.sysl` | 111 | the atomics, by the mapping clang uses | step 9: the vocabulary says that an access is atomic and not how it is ordered |

## Rules a person wrote

Authored rules, for keys that derivation and the level-1 search leave open. Each is checked against the semantics as a derived one is, so none can be wrong; the question is why the
search does not find it. No target has any. There were 45 lines, 24 of Power, Hexagon and RISC-V and 21 of Bitty8, which facts of arithmetic in the engine replaced (D3047, D3051,
D3052). One written again needs a row here.

| code | lines | what they say | why they are written |
|---|---|---|---|

## Programs handled for another reason

Code that reads or finishes a program and chooses nothing. It is listed so that a choice put among it is seen.

| code | lines | what it does |
|---|---|---|
| `a64/level.sysl` | 161 | the verifier of A64's level, which the described targets have from their descriptions |
| `a64/print.sysl` | 153 | MIR as text |
| `a64/run.sysl` | 379 | the interpreter of selected MIR |
| `a64/rule_check.sysl` | 72 | the hand-written rules handed to the selection check |
| `a64/alloc.sysl` | 16 | allocated MIR checked and printed |
| `a64/final.sysl` | 103 | what final code owes: offsets, saves, arrivals |
| `a64/frame.sysl` | 83 | the frame hook's: each frame address its distance from `sp`, through `x16` where it is far, since A64's forms are not encoded in the description |
| `a64/target.sysl` | 1 | the frame hook |
| `a64/encode.sysl` | 133 | the bytes of a function, with branches lengthened where they do not reach |
| `a64/object.sysl` | 11 | the encoded module as an object's code |
| `a64/linux.sysl` | 25 | what a Linux object cannot say yet, refused |
| `a64/pipeline.sysl` | 6 | the stages handed A64's selector and verifiers |
| `b8/level.sysl` | 24 | the stages handed the shared selector, the rules and the verifier |
| `b8/finish.sysl` | 15 | the frame hook: a return and an incoming argument's load, once the frame is laid out |
| `b8/object.sysl` | 14 | each function assembled by the shared assembler |
| `power/level.sysl` | 24 | as Bitty8's |
| `power/show.sysl` | 20 | selected code written and counted, for the corpus |
| `hex/level.sysl` | 24 | as Bitty8's |
| `rv/level.sysl` | 16 | as Bitty8's |

## The hooks

A shared pass asks a target through the methods of `Target`, `Stages`, `Backend` and `Level`. Most are answered from the description. These are the ones a target answers itself in the
place of a default, and the fact each states. A hook that answers with a choice does not belong here, however small.

| hook | targets | the fact |
|---|---|---|
| `state_ops` | `a64` | the flags a form reads and writes, from the description, kept once made |
| `frame` | `a64`, `b8` | what the laid-out frame finishes: see `frame.sysl` and `finish.sysl` above |
| `machine_rules` | `a64` | the rules derived from the description, for the back session |
| `boundary_check` | `a64` | the widths the convention does not place |
| `ready_hooks` | `a64` | whether an object can list what runs at the end |
| `os_check` | `a64` | what a Linux object cannot say yet |
| `leaf_area` | `a64` | Linux has no red zone |
| `thread_local_cost` | `a64` | how many instructions a thread-local's address is |
| `names_blocks` | `a64` | `br.label` goes to a block by its address |
| `turned` | `a64` | each conditional branch's opposite |
| `loop_align` | `a64` | how many bytes the machine decodes at once |
| `constant_cost` | `a64` | a symbol's address is two instructions |
