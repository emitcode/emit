# EMIT — RISC-V

The target `rv` (`rv/`, module `org.emitcode.rv`) is here to test EMIT's founding claim: that a target is a fairly small
description, and that good code follows from the engine's design. It is data only. There is no selector in it, no rule for
one instruction, and one authored line. This page says what it chose, and then the part that matters most: what the
engine derived from the description, what it searched for, what had to be written by hand, and what it cannot do yet.

It climbs rungs 1 to 3 of [`backends.md`](backends.md) § The bring-up ladder: a sound description, every encoding held to
LLVM's assembler, and selected code run against the IR interpreter. It has no frame, no allocation, no object file, and
runs no program.

## What is described

| | RV64 | RV32 |
|---|---|---|
| base integer (I) | yes | yes |
| M, Zba, Zbb, Zbs, Zicond | yes, each a switch | yes, each a switch |
| C | yes, as short encodings | yes |
| F, D | **no** | **no** |
| A | **no** | **no** |
| V, compressed subsets, privileged instructions | no | no |

F, D and A are not begun. The features for them are not listed, so asking for one is refused by name.

- **Features (D2920, D2921).** `rv64` and `rv32` are a group, of which one is on. Each extension is a switch, off until asked
  for. A form says once which it requires; off, it is not the target's, and no rule, encoding, constant or memory form of
  it exists.
- **One description, two widths (D2922).** The width is a parameter. The manual defines the instructions over XLEN, so its
  words carry over. The forms only RV64 has require `rv64`.
- **x0 (D2923).** The bank names the register that always reads as 0. A class may hold it or leave it out. A form's operand
  whose class holds it can read a 0 for nothing, and a form with such an operand set to 0 makes constants: `addi d, x0, k`.
- **The legal table (D2924)** has one register width, XLEN. An `i32` on RV64 is promoted, and `addw` and its kin are 64-bit
  operations that sign-extend, as their semantics say. A 32-bit value crosses a call sign-extended (D2926).
- **C (D2934)** adds no form. Each of its instructions is a guarded short encoding of one the base has.

## Where the rules came from

Of RV64 with M, Zba, Zbb, Zbs and Zicond:

| source | what |
|---|---|
| **derived** from semantics (level 0) | every arithmetic, logical, shift and count instruction, both high products, the divisions, `slt`/`sltu` and their immediates, `sh1add`…`sh3add` and their `.uw` forms, `add.uw`, `slli.uw`, `andn`, `orn`, `xnor`, the minima and maxima, the rotates, `rev8`, `sext.b`, `sext.h`, `zext.h`, `bset`, `bclr`, `binv`, `bext`, `bexti`, `czero.eqz`, `czero.nez`, and every `…w` instruction |
| **searched** (level 1) | `not`, `neg`, the comparisons no instruction makes, the ten branches, a comparison with 0, and the shift pairs that extend where Zbb or Zba is off: 26 lines, generated |
| **the shared selector** | constants, loads and stores with their extension, `x0` for 0, arguments, calls, branches |
| **legalisation** | without M a call for `mul` and `div`; without Zbb the counts, rotates, reversals, minima (D2939) |
| **authored** | one line: a `select` of two values with Zicond |

`tests_select.sysl` holds the claim: for thirty-four operations, exact text with the extension on, exact text with it off, and a
check that neither the base nor all the *other* extensions together ever print that instruction. Nothing outside the
description names one of them.

## What RISC-V made the engine learn

Each of these is in shared code, and says nothing of RISC-V.

| ability | decision | who else gains |
|---|---|---|
| switches with implications, and forms that require them | D2920, D2921 | every target |
| a zero register read as a constant, and named by its reader | D2923 | the 48K, whose `r0` is one |
| guarded divisions, minima and high products read as themselves | D2927, D2933 | A64: `smulh` and `umulh` derive |
| loads that extend and stores of low bits as memory forms | D2928 | the 48K once its loads carry no alignment `need` |
| constants found by running the rules backwards | D2929 | any load-store target |
| rules at a promoted width spelled as legalisation spells them | D2931 | any target with one register width |
| a match priced by its whole tree | D2935 | Bitty8, the 48K |
| truth values worked on in their registers | D2936 | the 48K |
| nothing selected that nothing reads, constants folded | D2937 | Bitty8, the 48K |
| families legalisation writes out where a table says so | D2939 | Bitty8, the 48K, which refused them |
| `min` and `max` read from a `select` | D2940 | A64, when it selects by rules |
| guards that range a register; overlaps decided word by word | D2934, D2938 | any target with 16-bit encodings |

## What is missing

This is the list the item is for. Each row is the smallest IR that shows the gap, with every extension described here on. "Today"
is what is selected before allocation, "clang" is clang 23.1.8 at `-O2` for the same C. The last column names the ability, not
the instruction. `docs/places.md` is the proposal on the branch `places-design`.

| IR | today | clang | what the engine lacks |
|---|---|---|---|
| `clz i32`, returned | `clzw`; `addiw` | `clzw` | **what is known of the bits above a value.** The count is at most 32, so extending it says nothing. Places' `Reg(class, upper)` |
| `cmp.ult i32 %a, %b` of two parameters | `slli.uw`; `slli.uw`; `sltu` | `sltu` | the same: the convention already sign-extends both, and equal extension of both sides keeps an unsigned order |
| `load i32`, returned | `lwu`; `addiw` | `lw` | the same: the use wants the sign, and the load picked its extension without asking |
| `ext.s i32` of `load i8`, returned | `lbu`; `sext.b`; `addiw` | `lb` | the same, across a promoted extension |
| `store i8` of `trunc %a` | `andi 255`; `sb` | `sb` | **which bits a user reads**, the same question asked from the other end |
| `shl.poison i32 %a, %b` | `slli.uw`; `sll`; `addiw` | `sllw` | the same: an amount that is not poison is below 32 |
| `cmp.eq %a, i64 5` | `addi`; `sub`; `sltiu` | `addi`; `seqz` | **a pattern with an immediate, searched.** The catalogue compares registers, so no composition uses `addi` of the negated number |
| `cmp.sle %a, i64 5` | `addi`; `slt`; `slti` | `slti a, 6` | **an immediate that is a function of the constant**: here one more |
| `or %a, i64 1<<40` | `addi`; `slli`; `or` | `bseti` | the same: the bit's number. `bseti`, `bclri` and `binvi` are refused by derivation because they "compute on immediates alone" |
| `load i64` at `%p + 2048` | `lui`; `addi`; `add`; `ld` | `addi`; `ld` | **one constant split between two immediates** |
| `i64 0x123456789abcdef0` | 8 instructions | 2, from memory | **a constant pool**, and a cost to choose it by |
| `i64 0x5555555555555555` | 8 instructions | 4 | **a value used twice in a constant's plan**: `x + (x << 32)` |
| `mul %a, i64 3` | `addi`; `mul` | `sh1add` | **a product by a constant from the target's own additions and shifts**, priced against `mul` |
| `or (shl %a, 13), (shr.u %a, 51)` | `srli`; `slli`; `add` | `rori` | the optimiser does not name a rotate. Named, it would be selected |
| `select (%a < 0), -%a, %a` | `slt`; `sub`; `czero` ×2; `or` | `neg`; `max` | `abs` is written out by the legal table, but nothing recognises it in a `select`, and `max(a, -a)` is not searched |
| `select %c, %a, %b` | right, but authored | the same three | **a search that joins two values computed apart.** Level 1 follows chains, so it stops at two steps that meet |
| `ext.s i128 a × ext.u i128 b`, high half | expanded | `mulhsu` | the IR has no mixed-sign high product |

Four gaps are not about selection.

- **Traps.** `add.trap.s` whose overflow is only raised is left to selection by D1204, and the shared selector has no role
  for a trapping form. `ebreak` is described and has nowhere to go.
- **The calling convention.** Three of the psABI's rules cannot be said. A scalar of more than two registers goes by the address
  of a copy (C has none on RV64; `long double` is one on RV32). A value of two registers that finds one left is
  split between it and the stack; and a variadic one aligned to two registers starts at an even one. The last two need a pool to
  give part of a value. `abi.sysl` says so, and none is approximated.
- **A target is a type.** `Target` has no instance, so the features in force are kept beside it, per thread (`rv_use`). A
  compiler for two subtargets at once would want them on the module.
- **A high product without M** is refused at a register's width. Nothing in EMIT makes one there, as division by a
  constant asks the table first.

The first six rows are one ability. On RV64 it is worth more than all the others together, because every `i32` pays for it.

## Beside clang

Seventeen small functions, `-O2` on both sides, with M, Zba, Zbb, Zbs and Zicond. Instructions are counted without the
return. EMIT's are before allocation, so a copy it might add is not counted, and neither is `x0`. `tests_compare.sysl` holds EMIT's column. This says how these functions compare, and nothing of any program's
speed.

| function | EMIT | clang | the difference |
|---|---|---|---|
| `max` | 1 | 1 | |
| `a / b`, `int` | 1 | 1 | |
| `a & -a` | 2 | 2 | |
| average of two `unsigned`, through 64 bits | 4 | 4 | |
| `p[(i + j) / 2]` | 7 | 6 | `srai`; `srli` for the sign bit, where one `srli` reads it |
| `x * 3` | 2 | 1 | product by a constant |
| `((a + b) * 4 - c) ^ b`, `int` | 5 | 4 | `subw` in the middle, as `xor` of extended values is extended |
| clamp to 0…255 | 4 | 3 | `max` with 0 left a `select` |
| `p[i]`, `int` | 4 | 2 | bits above |
| `a \| 1 << 40` | 3 | 1 | an immediate that is a bit's number |
| rotate by 13 | 3 | 1 | the rotate is not named |
| `(h ^ c) * prime`, `c` a byte | 6 | 4 | bits above; a bit's number |
| three bytes to one word | 7 | 4 | bits above, three times: the convention zero-extends them |
| `abs` | 5 | 2 | `max(a, -a)` |
| saturating `a + b` | 6 | 3 | `min` with `~b` |
| `a / 10`, unsigned | 10 | 6 | a constant's plan that uses a value twice |
| `c >= '0' && c <= '9'` | 11 | 2 | a range as one comparison, and bits above |

None is shorter than clang's. Four are equal.

## Tests

- `tests_describe.sysl`, rung 1: each base alone, each extension alone on its base, and all together verify clean.
- `tests_table.sysl`, rung 2: 1,411 cases for RV64, 1,061 for RV32, and 877 and 692 more with C, each operand at its
  boundaries. Each is printed, encoded and decoded, and held to bytes. **Where they come from:** `tools/rv-oracle` had `llvm-mc` of LLVM
  23.1.8 assemble them, and the bytes are kept in `tests_table*_data.sysl`, so the suite needs no tool.
  One difference is deliberate. LLVM shortens `add a0, x0, a1` to `c.mv` and `addiw a0, x0, 1` to `c.li`, which are other instructions
  with the same effect. Here one word is one form's, so those stay four bytes. It costs two bytes where selection writes such an `add`.
- `tests_level1.sysl`: the search finds what the tables hold, every rule passes the check, every key is covered for each feature set.
- `tests_rung3.sysl`, rung 3: selected code run against the IR interpreter at both widths, for each extension and for all.
- `tests_select.sysl`, `tests_abi.sysl`, `tests_compare.sysl`: exact text, the convention, and the table above.
