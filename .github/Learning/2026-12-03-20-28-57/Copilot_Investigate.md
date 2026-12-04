# !!!INVESTIGATE!!!

# PROBLEM DESCRIPTION

Continuation from `TODO_TASK2.md`.
1. Put extended token tests from `TestToken.cpp` to `TestTokenExtended.cpp`.
2. Move extended-token walking from `RegexLexerColorizer` into `RegexLexerWalker`. Limit changes to `RegexTokens` and its enumerator to using `RegexLexerDefinition` when `RegexLexerBase_` is removed.

The main idea of the refactoring is that, shared work should be put into `RegexLexerWalker`, but do not force yourself to share everything, something might need duplication because natural structure difference, but try your best to reduce this part:
- `IsClosedToken` are helper functions that are not involved in the parsing, we can add a new parameter `bool processExtendedToken`:
  - When it is false, it only considers about the DFA table like what it is now.
  - When it is true, when the prefix is not an extended token the semantic does not change, but when the prefix is an extended token it should do the searching.
- `ReadInput` is not affected it is for filling `readingBuffer` and `readingLength` to get a complete `char32_t` lazily.
- Two `Walk` functions are helper function, meanwhile `WalkScalar` is the shared one:
  - Rename them to `WalkDFA` and `WalkScalarDFA`, feature unchanged.
  - Add `WalkExtended` and `WalkScalarExtended`.
    - Given that `RegexLexerWalker` only has `pure` and `stateTokens` the information is not enough, we are going to take `extensions` and `canReachExtension` here too. But in order to make the thing clearer, the 4 thing should be put into a struct, and such struct is used in both `RegexLexerBase` and `RegexLexerWalker`, we can call it `RegexLexerDefinition<T>`.
    - There are two `WalkDFA` but in `WalkExtended` it does not make sense to have two version, because calling `WalkExtended` definitely want to know when it ends.
    - `WalkExtended` and `WalkScalarExtended` will take one `T` or `char32_t` just like `WalkDFA` and `WalkScalarDFA` to search for the extended token.
    - `WalkExtended` and `WalkScalarExtended` will need to take a state struct representing the searching state. You need a struct if the state needs multiple variables.
      - The `state` argument is not a reference, it represents the `state` of the last `Walk` result, it should be a final state. This is used to decide if a token is an extended token.
      - If `state` is not the final token of an extended token DFA, the function should `CHECK_ERROR`.
      - The `searchingState` argument will be the searching state.
      - Both functions return `bool`. Return `false` while searching and `true` on the input that completes the first postfix. A caller that exhausts its complete input with the search still pending treats the postfix as missing.
  - By doing this, `RegexLexerWalker` becomes a full featured walker, meanwhile it doesn't remember any state except for `readingBuffer` and `readingLength`.
- `RegexLexerBase_::TokenExtension` is definitely a wrong thing, it just mean `RegexLexerBase_` is no longer qualify a non-template class. Merge it with `RegexLexer_<T>`.
  - Helper functions like `IsExtended` and `GetDelimiter` could be moved into the new `RegexLexerDefinition<T>`:
    - I would like to call them `IsExtendedToken`, `IsExtendedFinalState`, `GetExtendedTokenPostfix`.
  - There will be no more `RegexLexerBase_`.
- Make `RegexLexerColorizer` to use `RegexLexerWalker` completedly like how it used to be, so that the boundary is clear, `RegexLexerWalker` processes walking, `RegexLexerColorizer` processes colorizing.
  - It should not take `RegexLexerBase_` as a constructor argument, use `RegexLexerWalker_<T>` instead just like how it used to be.
- Test cases should be added for `WalkExtended` and `WalkScalarExtended`, put them in `TestLexerExtended.cpp` too.
- To clarify, an extended token stops at the eariest found postfix, I think the current implementation is already in this way, but you need to verify and add test cases for this.
- All template instantiation thing should be put at the end of the file in the "Template Instantiation" comment group, targeting files in `Source` folder even one is not touched in this task.

## DETAILS

### Test files

The existing extended-token cases and their `ExtendedLexerTests::AssertTokens` helper are in `<VlppRegex repo>/Test/Source/TestLexer.cpp`. Move them to `<VlppRegex repo>/Test/Source/TestLexerExtended.cpp` with the new walker cases. The ordinary lexer and Unicode tests still use the original file. Reuse the definitions in `<VlppRegex repo>/Test/Source/ColorizerCommon.h`. Register the new file beside the lexer tests in `<VlppRegex repo>/Test/UnitTest/UnitTest/UnitTest.vcxproj` and `<VlppRegex repo>/Test/UnitTest/UnitTest/UnitTest.vcxproj.filters`.

### Definition and callers

- In `<VlppRegex repo>/Source/Regex/RegexLexer.h`, let `RegexLexer_<TDefinition>` own one compiled definition containing `pure`, `stateTokens`, `extensions` and `canReachExtension`. Definition and input encodings are independent. For example, a UTF-32 lexer can return a `RegexLexerWalker_<char8_t>`. One way to support this is to borrow the typed definition and dispatch on its encoding when formatting the postfix. Share the compiled tables and preserve preparation of the related-final-state table for partial tokens. The parameterless `lexer.Walk()` still creates a wide walker. The rename applies to the walker's two stepping overloads and their scalar implementation.
- `RegexTokens_<TInput>` in `<VlppRegex repo>/Source/Regex/RegexTokens.h` stores the base reference. Both `CreateEnumerator` and `ReadToEnd` pass it to `RegexTokenEnumerator<TInput>` in `<VlppRegex repo>/Source/Regex/RegexTokens.cpp`. Pass the definition through these paths and adapt their lookups. The enumerator keeps its existing `MatchHead` and bounded delimiter search. The moved `AssertTokens` helper can take a typed lexer and be called separately for the original and deserialized lexers in place of the array of base pointers.
- Construct `RegexLexerColorizer_<TInput>` from a walker. Its opener scan currently reads the DFA, token IDs and extension reachability directly in `<VlppRegex repo>/Source/Regex/RegexLexerColorizer.cpp`. Obtain those decisions through the walker. The colorizer owns fragment history, save/restore, and buffer-relative callbacks. Run `extendProc` once the built-in search has recognized the complete token, including its postfix.

### Walking an extended token

- `IsExtendedToken` takes a token ID. `IsExtendedFinalState` checks that the state is accepting, then looks up its token ID in `stateTokens` and tests that ID. An unfinished opener can still reach an extended final state. Keep the last accepting state and its length until the longest opener is decided, with definition order breaking ties. The DFA step can already have restarted on the scalar that stopped the previous token. Replay lookahead starting immediately after the winning extended opener. Once the first postfix completes, subsequent units belong to the next token.
- Initialize caller-owned search state with the exact opener slice and `GetExtendedTokenPostfix`. The openers `R"x(` and `R"y(` can reach the same state but produce different postfixes. If the formatted postfix is empty, complete the search at the opener boundary before calling either stepping method. If both opener and postfix are empty, whole-input tokenization consumes one unrecognized scalar to make progress.
- `vl::regex_internal::DelimiterSearch<T>::Read` in `<VlppRegex repo>/Source/Regex/RegexTokens.cpp` already returns on the first complete literal postfix and retains overlapping prefixes on a mismatch. Reuse that matching logic. Prepare the prefix table once per search and keep the match position in the copyable search state. `WalkExtended` feeds `ReadInput` one code unit at a time. While a scalar is incomplete it returns `false` with the postfix position intact. `WalkScalarExtended` takes the complete scalar. Both validate the supplied extended final state with `CHECK_ERROR`. At a color-buffer boundary the colorizer saves a pending search for the next call.
- Give both `IsClosedToken` overloads in `<VlppRegex repo>/Source/Regex/RegexLexerWalker.h` a trailing `processExtendedToken` defaulting to `false` for existing calls. In extended mode a winning extended opener stays open through a partial postfix and closes on the final scalar of the first complete postfix. Use local state for this bounded probe so a call during incremental walking preserves the walker's pending decoder units.

## VERIFICATION

1. Use the definitions `@` with literal postfix `aba`, then ordinary `[ab]+` and `!`. On `@aababa!`, both extended stepping methods must return `false` for `a`, `a`, `b` and `true` on the next `a`. This leaves `ba!` for the DFA. Check that both token enumeration and single-buffer coloring yield the following spans.

   | Token ID | Start | Length | Text |
   | --- | --- | --- | --- |
   | 0 | 0 | 5 | `@aaba` |
   | 1 | 5 | 2 | `ba` |
   | 2 | 7 | 1 | `!` |

   Split the same input into `@aab` and `aba!`. Save the colorizer state between calls. In the second buffer expect IDs 0, 1 and 2 at offsets 0, 1 and 3 with lengths 1, 2 and 1. Restore the snapshot and repeat.

2. Check both `IsClosedToken` overloads against the shared comment and number definitions, including a bounded buffer without a terminator. The omitted flag must agree with `false`.

   | Input | `false` | `true` |
   | --- | --- | --- |
   | `/*` | true | false |
   | `/*x*` | true | false |
   | `/*x*/` or `/*x*/7` | true | true |
   | `7` | false | false |
   | `7!` or an unrecognized `@` | true | true |

   With extended opener `(?a|abbbz)` and postfix `b`, `abb` is still open because a longer opener can win. On `abb!`, the winning opener is `a` and the first `b` closes it. Check both results in extended mode.

3. Start two searches from the accepted raw-string openers `R"x(` and `R"y(`. Feed both `)x"`. Only the first succeeds. Continue the second with `)y"` and check that it now succeeds. For an empty formatted postfix, verify completion at the opener both at end of input and with an ordinary token immediately following it. For both stepping methods, check that `-1`, a nonfinal state and an ordinary accepting state trigger `CHECK_ERROR`.
4. Use a captured supplementary character as the postfix and feed its UTF-8 and UTF-16 units separately. Copy the walker and the search state midway through the character. All earlier units return `false`. Both copies return `true` on its last unit and agree with one scalar step. Check the wide and UTF-32 paths and report token and color spans in input code units.
5. Run the existing cases for missing postfixes, nullable openers and mixed-encoding serialization. In `<VlppRegex repo>/Test/Source/TestColorizerExtended.cpp`, verify lookahead replay, split openers and postfixes, restored snapshots, and completion through `Pass`. The callback should see the whole token once and may extend into the next input. Previously reported buffers keep their original spans.

   With the shared definitions, parse `/*x` as complete input. Expect an unrecognized `/`, punctuation `*`, and identifier `x`. Colorize the same prefix, then an empty buffer, then `*/7`. The first call colors three comment units provisionally. The empty call emits no spans. With a callback that records tokens, the last call supplies the complete comment `/*x*/` exactly once and colors the two closing units at offset 0 and the number at offset 2.

6. Audit explicit instantiation declarations and definitions throughout `<VlppRegex repo>/Source`. The pure and rich interpreter header/source pairs lack the heading, the replacer pairs use the plural, and the delimiter-search instantiations precede the final group in the token files. Group them under the exact `Template Instantiation` heading at file end in their declaring namespaces. Distinguish explicit specializations (`template<>`) from instantiations. Verify that `Parse`, `Walk` and `Colorize` link for all four definition and input encodings after they move to the templated lexer.
7. After implementation, build Debug x64 and run the unit tests from `<VlppRegex repo>/Project.md`. Check that the new file ran, all selected tests passed, and the Debug log contains no leak report.

## REVIEW COMMENTS

# UPDATES

# TEST [CONFIRMED]

- Run the existing extended lexer cases from `<VlppRegex repo>/Test/Source/TestLexerExtended.cpp` and exercise both token enumeration paths. Check the first overlapping postfix, missing and empty postfixes, nullable openers, definition order and mixed-encoding streams.
- Exercise the walker's encoded and scalar stepping entry points, including invalid states, simultaneous raw-string searches and a copied decoder midway through a supplementary scalar. Check both closed-token overloads and upper bounds while the original decoder holds pending units.
- Check single-buffer spans and split-buffer continuations in `<VlppRegex repo>/Test/Source/TestColorizerExtended.cpp`. Verify saved snapshots, replay after a longer opener loses, empty buffers, callbacks that extend the token and completion through Pass.
- Link and exercise parsing, walking and coloring in each of the sixteen combinations of definition and input encoding. Audit the explicit instantiations under `<VlppRegex repo>/Source`.
- Build Debug x64, verify the new test file runs and inspect the final test totals and Debug output for leaks.

Before the refactor, the Debug x64 build succeeded with zero warnings and errors. The test runner reached the new lexer file and failed its walker capability assertion. Both new colorizer span cases passed on the original implementation.

# PROPOSALS

- No.1 Share the compiled lexer definition and move incremental recognition into the walker [CONFIRMED]

## No.1 Share the compiled lexer definition and move incremental recognition into the walker

Let each lexer own its DFA tables and typed extensions together. Walkers and token collections borrow this definition. Dispatch on the definition encoding when formatting captures from the accepted opener. Keep the enumerator's bounded search and fallback in place.

The walker will scan an opener while keeping the longest accepting checkpoint. Once the opener is decided, begin a copyable search for its formatted postfix and replay from the checkpoint. Match complete scalars against one prepared prefix table. The same bounded scan can serve the colorizer and the opt-in closure probe without changing the walker's pending decoder.

The colorizer will retain its buffer-relative callbacks, saved fragments and snapshot semantics. Its walker will provide the token, reachability and postfix decisions. Document the new stepping functions, group explicit instantiations at file end, and exercise every pair of definition and input encodings.

### CODE CHANGE

The typed `RegexLexerDefinition<T>` in `<VlppRegex repo>/Source/Regex/RegexLexer.h` owns the compiled DFA, token IDs, reachability and extensions. Each borrowed definition refers to those tables and dispatches postfix formatting against the original definition encoding. `RegexTokenEnumerator<T>` in `<VlppRegex repo>/Source/Regex/RegexTokens.cpp` keeps its `MatchHead` and bounded delimiter search. The walker in `<VlppRegex repo>/Source/Regex/RegexLexerWalker.h` exposes `WalkDFA`, `BeginExtended`, `WalkExtended` and `WalkScalarExtended`. Its bounded opener scan and first-postfix search serve the closure probe and the colorizer. A saved search shares the prefix table and copies the scalar match position.

The new lexer test file covers the two walking modes, rejected states, independent captures, empty postfixes and copied Unicode decoders. The extended colorizer suite exercises first-postfix spans and an empty buffer between fragments. All explicit instantiations in the source tree are grouped under the singular heading at file end.

Review adds coverage for null-terminated pointer calls with a boolean flag, a nonzero postfix position during a partial UTF-8 scalar, an enumerator that outlives its token collection, and color spans for an empty formatted postfix.

MSVC reported C2666 for a pointer and a boolean because the flag could also convert to the bounded overload’s integer length. A forwarding overload accepts exactly a boolean for zero-terminated pointers. Integer arguments still select the bounded overload. The encoding matrix now uses the span recorder shared with the colorizer suite.

The colorizer keeps its public snapshot fields in their original order and passes the three DFA checkpoint values to the walker. The overlap test also restarts from a snapshot initialized with the original three aggregate arguments.

### CONFIRMED

On `@aababa!`, both stepping methods returned false for the first three body scalars and true on the fourth. Enumeration and coloring produced `@aaba`, `ba` and `!` at offsets 0, 5 and 7 with lengths 5, 2 and 1. Splitting after `@aab` gave the three expected second-buffer spans at offsets 0, 1 and 3. Restoring the snapshot reproduced them.

The bounded and string closure probes agreed with every comment and number expectation. The longer opener kept `abb` open. On `abb!` the walker replayed from the accepted `a` and closed on the first `b`. Searches for the two raw-string tags reached the same DFA state and closed on their own captured postfixes. Empty postfixes completed at the opener. Both stepping methods rejected all three invalid state categories.

For `😀:😀!`, parsing and coloring produced the following spans in the input encoding. Each of the four definition encodings exercised every input row. Copying the walker and search partway through a scalar preserved the remaining steps. A separate UTF-8 case also retained a nonzero postfix match position while the decoder waited for the last unit.

| Input encoding | Extended token start | Extended token length | Punctuation start | Punctuation length |
| --- | ---: | ---: | ---: | ---: |
| UTF-8 | 0 | 9 | 9 | 1 |
| UTF-16 | 0 | 5 | 5 | 1 |
| Windows wide | 0 | 5 | 5 | 1 |
| UTF-32 | 0 | 3 | 3 | 1 |

Whole-input parsing of `/*x` produced an unrecognized slash, punctuation and an identifier. Incremental coloring reported three provisional comment units, accepted an empty buffer, then supplied `/*x*/` to the callback once. The closing buffer contained two comment units at offset 0 and the number at offset 2. Callback extension into following input, completion through `Pass`, nullable openers and mixed-encoding serialization also passed.

The source audit found 127 explicit instantiation declarations and 127 definitions across 18 files. Each file has the exact final heading. The five explicit specializations remain with their implementations. The repository generator registered the new lexer suite in the Linux source inventory and makefile.

An incremental link reported MSVC LNK1163 on the test object. A clean Debug x64 rebuild of `<VlppRegex repo>/Test/UnitTest/UnitTest.sln` succeeded with zero warnings and errors. All 357 cases across 14 files passed, including both extended suites. The Debug log contained no skipped files or CRT leak report.
