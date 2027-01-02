# EMIT — Hexagon

Qualcomm's Hexagon, V68, the scalar core. It is here to test the shared engine and not to be used: it offers what AArch64 offers by other means,
and no line of description could be shared. The member is `hex/`: data and no selection code. What the engine cannot do from the data is this page's result.

Done: rungs 1 to 3 of [the ladder](backends.md) for integers. Not done: allocation, frames, object files and running programs (never intended here),
floating point (not begun), and the HVX vectors.

## Choices

- **One instruction a packet**, counted as instructions. A constant extender is a second encoding of its form, and is always written `##`. `.new`
  forms and hardware loops are left out. (D2950)
- **A predicate is a class of one bit**, bit 0, which every scalar form reads. (D2951)
- **32-bit values alone in the legal table.** The pairs' forms are described and wait. (D2952)
- **An access states the alignment it needs**, its own size, and one that is not so aligned is cut before selection. (D3011)
- **A level-1 table of 18** that the search makes, the shifts by a register among them (D3047). No rule is authored.
- **The C convention** is read off clang's code. The even pair of an 8-byte argument cannot be said. (D2955)
- A template leaves the destination out, `add ({a},{b})`, because it must start with a word and Hexagon's text starts with the destination.
  `hex_text` writes the assembler's own text.
- Left out of the description: `allocframe` and `dealloc_return`, accesses relative to `gp`, circular addresses, `:raw`, register forms of `cmpb` and `cmph`,
  extended jump targets, and a memop's extended offset.

The encodings are held to `llvm-mc` (`tools/hex-oracle`): every form and encoding with each operand at its boundaries, written to `tests_table_data.sysl`, so the
suite needs no tool. The semantics were written by hand and are checked by worked values in `tests_semantics.sysl`. No simulator or processor
has run them, so an error made in both would stand.

## Predicates, from the semantics alone

A production is written `place ← operation(places)`, as `places.md` does. `P` is a condition kept in a predicate, `R` a register.

| what | production | read from | today |
|---|---|---|---|
| `p = cmp.gt(r,r)` | `P ← cmp.sgt(R, R)` | its semantics, word for word | a derived rule, and used |
| `p = !cmp.gt(r,r)` | `P ← cmp.sle(R, R)` | the negation carried into the relation | derived, used |
| `r = mux(p,r,r)` | `R ← select(P, R, R)` | its semantics | derived, used |
| `if (p) jump` | `branch ← P` | the form's condition is its operand | only in 10 level-1 pairs with each comparison |
| `p = and(p,p)`, `p = and(p,or(p,!p))` | `P ← and(P, or(P, not P))` | its semantics | derived, used for `select`, never for a branch |
| `r = p` | `R(any above bit 0) ← P` | one bit known, seven unspecified | refused: `unspec` |
| `if (p) r = add(r,r)` | `R ← select(P, add(R, R), R)`, the last tied to the result | `select(p, add(a, b), d)`, `d` a used definition | refused: four operands |

Three things follow.

1. **A joined condition needs no rule of its own.** `P ← and(P, P)` covers a chain of any length, as `ccmp`'s production does. A branch must then be one
   production, `branch ← P`. A table pairing setters with branches, which level 1 is, has no row for `and`.
2. **A conditional form is `select` over any operation.** The tie to `d` says what the untaken path leaves. So it is chosen like any fused form,
   and costs a copy where `d` is still wanted. The engine must see `d` as an operand and as a constraint at once.
3. **`mux(p,#1,#0)` is how a condition becomes a number.** It is the machine's `cset`, and falls out of `R ← select(P, #, #)` once `ext.u(k)` is known to
   be `select(k, 1, 0)`. The engine looks for an `ext.u` form instead and finds none.

## The corpus

Both compilers at `-O1`, one instruction a packet, with the return counted and the arguments' pseudo-operations not. clang is LLVM's own, for `-mcpu=hexagonv68` with
`-fno-vectorize -fno-unroll-loops -fomit-frame-pointer`. EMIT's optimiser changes only `mulhi` here (21 at `-O0`), so the
differences are selection's. The IR, each function's code and the counts are in `tests_corpus.sysl`.

| what is missing (gap) | function: EMIT / clang | the best code |
|---|---|---|
| fused operations, once left apart (1) | `add_shl` 2 / 2; `mla` 2 / 2; `logic` 2 / 2; `maclast` 2 / 2; `joined3` 6 / 9 | `+= asl`, `+= mpyi`, `^= and(,~)`, `add(#10,mpyi)`, `and(p,or(p,p))`. clang branches for `joined3` |
| immediates computed (5; 4 is closed) | `field` 2 / 2; `sfield` 2 / 2; `insert` 2 / 2; `minus` 3 / 2; `in_range` 4 / 3 | `extractu`, `extract`, `insert`, `add #-5`, `cmp.gtu(x,#9)` with the `mux` turned |
| a bit as a condition (17) | `bit_test` 4 / 3 | `tstbit` or `bitsclr`, then `mux` |
| addresses and memory (8, 9, 16) | `element` 3 / 2; `store_k` 3 / 2; `add_to` 4 / 2; `byte` 2 / 2; `global_load` 3 / 2 | `memw(a+i<<#2)`, `memw=#5`, `memw+=`, `memub`, one load at the symbol |
| conditions where they are (2, 6, 7, 15) | `br_joined` — / 8; `is_less` — / 3; `is_equal` — / 2; `param_bool` 3 / 3; `br_param` — / 3; `not_bool` 4 / 3 | a branch on `p`; `mux(p,#1,#0)`; `r=cmp.eq`; `tstbit` of the argument; the `mux` turned instead of a `not` |
| things done under a predicate (3, 11) | `cond_add` 4 / 4; `cond_store` 6 / 3 | clang writes `cmp; mux(p,c,#0); add` for the first; `cmp; if (p) add` with the result tied to `d` is as short, and shorter where `d` is where the result goes. `if (p) memw` |
| loops (5, 10, 19) | `sum` 11 / 7 | EMIT's loop is 8 instructions a turn, clang's 4: `memw(p++#4)`, `cmp` with 0, no extra jump |
| 64 bits (12) | `add64` — / 2; `mulhi` 20 / 2 | `add` of pairs; `mpy`, whose rule is derived but whose IR the legaliser has already split |
| constants and counts (14, 15) | `ret_neg` 2 / 2; `leading` 2 / 2 | `r0=#-7`; `cl0` |
| nothing missing | `choose` 3 / 3; `smin` 2 / 2; `absolute` 2 / 2; `cond_mov` 3 / 3; `two_ways` 6 / 5; `big` 2 / 2; `mask` 2 / 2; `neg_const` 2 / 2; `var_shift` 3 / 3; `sel_const` 3 / 3; `sel_and` 3 / 3; `joined` 5 / 6; `misaligned` 8 / 10 | as clang, but for `two_ways`, where it runs one side under a predicate, `joined`, where it uses two selections, and `misaligned`, where it shifts two bytes on their own and copies the result |
| not compared | `call_it` 3 / 6 | clang's 6 have a frame and a copy, which EMIT makes after selection |

— is a refusal: 5 of the 43. Over the 36 others compared (without `call_it` and `mulhi`) EMIT writes 122 instructions and
clang 111.

**What another target did for this one.** The first measurement refused 8, and wrote 121 instructions where clang writes 95 over the 32 others. Those 32 were then 111. The work
was done in shared code for RISC-V, by somebody who had not seen Hexagon: a match priced by its whole tree (D2935), memory forms chosen by the bits moved (D2928), and
constants read as the immediate reads them (D2929). Nothing in `hex/` changed but the text its tests expect. Bit maps
([`bitmaps.md`](bitmaps.md)) did it again: `insert` and `extract` are one instruction each, a byte loaded is not masked at `-O0`, and `not_bool` compiles there. They took 117 to 114 over the 35.

## The gap table

*Places* says whether [`places.md`](places.md) as first written covers it.

| # | smallest IR | today | the machine | the ability missing | places |
|---|---|---|---|---|---|
| 1 | `s = shl b, 2; r = add a, s` | `r += asl(b,#2)`, since D2935 | `r += asl(b,#2)` | Nothing now. A match's price left out the work it left to do, so `add(r,r)` tied with `add(r, shl(r,#))` and the first won. 67 accumulating and compound rules were derived, and none that tied was chosen. | yes: `cost(value, place)` adds the operands' costs. Until then, let the larger pattern win a tie |
| 2 | `k = cmp.slt a, b; l = cmp.eq c, d; m = and k, l; br.if m` | refused: `no rule branches on a value of 1 bits` | `cmp; cmp; and; if (p) jump` | A branch on a condition where it is. `branch_value` wants a comparison of the value with 0. An `i1` parameter is the same. | yes: readers apart from setters |
| 3 | `s = add d, c; r = select k, s, d` | `add; mux` | `if (p) d = add(d,c)` | Graph nodes of more than three operands, and an operand tied to the result, priced by whether it lives on. 12 predicated forms and `insert` are refused for the first. | partly: `ccmp` shows `select` in a production; nothing is said of four operands or of a tie |
| 4 | `s = shr.u x, 5; r = and s, 63` | `extractu(x,#6,#5)`; `insert`, `extract` and the single-bit forms the same way, since D3031 | `extractu(x,#6,#5)` | Nothing now: the immediates are read back from the bit map ([`bitmaps.md`](bitmaps.md)). | not as first written; its step 2 since |
| 5 | `r = sub x, 5`; `k = cmp.ult x, 10`; `r = mul x, −7` | the constant in a register; `##4294967289` | `add(x,#-5)`; `!cmp.gtu(x,#9)`; `-mpyi(x,#7)` | The same, by an identity: `x − c = x + (−c)`, `x < c = !(x > c − 1)`, off its ends. The 10 keys of `br` have only register rules, so `br (x == 0)` makes a 0. | no, except `cbz` |
| 6 | `r = ext.u (cmp.slt a, b)` | refused: `no rule widens 1 bits to 32` | `cmp; mux(p,#1,#0)`, or `r = cmp.eq(a,b)` | A condition into a register, found among the forms whatever they look like. `ext_bool` also looks past the derived rule `ext.u(cmp.eq)`. | yes in kind (`cset` needs no pattern); missing: that it may be a `select` of two constants |
| 7 | `c: i1, a: i32` as parameters | `tstbit(r0,#0)` after both, since D3001 | the same | Nothing now. The arguments were received and narrowed in turn, which the MIR verifier refuses: a bug in shared code, mended when Power met it too. | not a matter of places |
| 8 | `p = ptr.add a, (shl i, 2); load p` | `asl; add; memw(p+#0)` | `memw(a+i<<#2)` | Address shapes past base and offset: index scaled, a symbol (`memw(##g)`), and a stored constant (`memw(p+#4)=#5`). | yes: `Address(shape)`, `Immediate`; a symbol in a shape is not mentioned |
| 9 | `o = load p; s = add o, x; store s, p` | `memw; add; memw` | `memw(p) += x` | **Memory as the place of a result**: `[A] ← add([A], R)`, where nothing between the two may touch `A`. | no: a load is a production, a store is not |
| 10 | `x = load p; q = ptr.add p, 4` | `memw; add` | `x = memw(p++#4)` | A form with a second result tied to its base, for two operations not joined in the graph. | no: named in its table, given no mechanism |
| 11 | `br.if k, ^s, ^n; ^s: store v, p; br ^n` | a branch, two jumps | `if (p) memw(p) = v` | An effect under a condition, in the semantics' vocabulary first, then a small region folded into its branch. | no |
| 12 | `r = add i64 a, b` | refused: `add.over: the shared selector does not select it` | `add(r1:0,r3:2)` | A register pair as the place of a 64-bit value. The legal table has one widest width, which every argument then takes, and the legaliser splits before selection can choose. 20 rules wait. | no: it speaks of pairs for the allocator only |
| 13 | `load i32, p, align 1` | four `memub`, joined, since D3011 | four `memub`, joined | Nothing now. No form could state the alignment it needs, and `memw` was selected, which traps. | not a matter of places |
| 14 | `r = clz x` | `cl0(x)`, since RISC-V asked for the counts | `cl0(x)` | Nothing now for `clz` and `ctz`, whose rules were derived all along. `bitrev` and `bswap` are not tried here. | not a matter of places |
| 15 | `ret i32 −7`; `xor k, i1 1` | `r0 = #-7`, since D2929; `not(p)`, since D3032 | `r0 = #-7`; `not(p)` | Nothing now. (The first was a constant read as an unsigned number; the second a constant of one bit, which no form makes and a `not` needs none of.) | `Constants` covers the first |
| 16 | `b = load i8, p; r = ext.u b` | `memub(p)` at every level, since D3032 | `memub(p)` | Nothing now: the load's semantics says that the upper bits are 0. | `Reg(class, upper)` |
| 17 | `k = trunc i1 (shr.u x, 5); select k` | `lsr; and #1; cmp; mux` | `tstbit(x,#5); mux` | An `i1` truncation kept until selection. The legaliser makes it `and` and a comparison before the derived `tstbit` rule can match. | partly: `tst` is there; the legaliser is not |
| 18 | `select k, a, b` with `k`'s bit in `r` | refused, `unspec` | `r = p`, `p = r` | A register whose upper bits are unknown, so that a predicate can be spilled or passed. | yes: `upper` = `any` |
| 19 | a loop that ends in `br.if c, ^loop(…), ^done` | the back edge is a block of its own: one more jump each time | the branch goes back itself | Copies for block parameters placed so the edge needs no block, and the branch turned. | no: layout |
| 20 | `func(i32, i64)` | the `i64` in r1 and r2 | r3:2, r1 left empty | A convention action that aligns the registers it takes. | not a matter of places |
| 21 | `shl.mod a, n` | found by the search: the count masked, then the shift (D3047); the shift alone where the count is promised (D3050) | derived | Semantics wider than 64 bits in derivation (the shift's signed 7-bit amount needs 128) would give the shift itself as a level-0 rule. | no |
| 22 | any form | the template starts with a word | `d = add(a,b)` | A syntax whose destination comes first. | not a matter of places |
| 23 | a counted loop; `cmp` and `jump` | — | `loop0`; `if (cmp.eq(r.new,#0)) jump`; packets | A trip count; and a scheduler. Out of scope here. | no |

Found on the way, and not a gap of selection: with 8 taken from the legal table's access widths, compiling the corpus never ended and took over 20 GB. The function
was `byte`: a byte was cut into accesses that fit it, and there were none. Such a table is now refused by name (D3010).

The size of it: 1,821 lines without tests, of which 1,360 are the forms, their encodings and their semantics; no authored rules; no hooks.

**What places.md is missing**, in order of what it would give Hexagon: an immediate computed from the pattern's constants (4, 5); a pattern node of more than three
operands with a tied one (3); memory as a place (9); the width a value is legal in, chosen by class (12); an address form with a second result (10); and effects
under a condition (11).

**What needed no design** is done: 1, 7, 13, 14 and the first half of 15.
