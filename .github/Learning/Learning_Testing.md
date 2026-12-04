# !!!LEARNING!!!

# Orders

- Measure lexer enumeration and line coloring over the same fixed source [3]
- Exercise VlppRegex Unicode paths with scalar-sensitive encoded-input regressions [2]
- Test nested replacer anchors through both formatter overloads [1]
- Test incremental lexer boundaries across saved colorizer states [1]

# Refinements

## Exercise VlppRegex Unicode paths with scalar-sensitive encoded-input regressions

Use one common token-definition encoding and exercise `wchar_t`, `char8_t`, `char16_t`, and `char32_t` input paths through `Parse`, both `WalkDFA` overloads and `IsClosedToken`, `Colorize`, and `Pass`. Use `/w+` to expose unrecognized fallback that restarts inside a multi-code-unit scalar, an explicit token such as `[𦁚]+` or `[𣂕𣴑𣱳𦁚]+` for a scalar-sensitive recognized transition, and `/W+` only as positive control because raw UTF-8 bytes or UTF-16 surrogates can also satisfy it.

Assert exact token and callback counts, starts, lengths, rows, columns, complete-cluster spans, incomplete-prefix neutrality, token-boundary restart, and pending-state copy or restore in source-code-unit coordinates. Include exact-length non-null-terminated buffers, condition `wchar_t` expectations on UTF-16 versus UTF-32, prove the focused tests fail before the fix, and then run targeted and complete suites. Preserve UTF-8 BOM bytes `EF BB BF` in the existing Unicode test files.

Exercise `WalkDFA` and `WalkExtended` one encoded input unit at a time, including a copy during a partially decoded scalar with a nonzero matched delimiter prefix. Cover all sixteen definition/input type pairs for `Parse`, `Walk` and `Colorize`. Use an untouched copy to check that a bounded closure probe preserves an interrupted walk.

## Test nested replacer anchors through both formatter overloads

Use unequal inner and outer capture lists, a missing inner anchor, and a nested expansion in the separator. Assert the same text through both formatter overloads and check the measured length, terminator and buffer boundary.

## Measure lexer enumeration and line coloring over the same fixed source

Use the checked-in C++ fixture in `<VlppRegex repo>/Test/Resources/GacUI.cpp` for both `NDEBUG` benchmarks. Prepare the lexer and line ranges before timing. Count enumerator steps without collecting tokens. Color each line body with an empty span callback and feed its actual terminator through `Pass`, including empty lines and the final unterminated line. Create a fresh enumerator or colorizer for each pass and check token counts after timing. Keep diagnostic token dumps out of the benchmark.

When comparing recognition implementations, compare complete token fields with pointers expressed as offsets, and all color callback spans and IDs, in a separate equivalence run. Timed comparisons use repeated Release x64 runs of the same workload.

## Test incremental lexer boundaries across saved colorizer states

Exercise the first overlapping closer, identical opener IDs with different captures, and a closer split across a reused buffer. Branch twice from the same saved state. Check each callback’s text and buffer-relative span, including the effect of `Pass` on a pending token.
