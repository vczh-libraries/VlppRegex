# !!!INVESTIGATE!!!

# PROBLEM DESCRIPTION

investigate repro TODO_TASK[2345]?.cpp has been finished, now its time to refactor RegexLexerWalker.
During previous works all token processing works are given to RegexLexerWalker, although works are not duplicated in RegexTokens and RegexColorizer, but it is duplicated inside RegexLexerWalker.
Here we are focusing on ScanOpener, FindPostfix and ReadToken which take const T* input, vint length as parameters: They are only used in RegexTokens or RegexColorizer, so move these functions back to their only calling class. Now instead of keeping their implementation, they should discard them completely and use RegexLexerWalker_'s functions which consume single code point. That's the meaning of not duplicating implementations.
Add XML comment for HasExtendedTokens and GetFinalToken
Before and after the work, you should run Release|x64 for 10 times, and remember the `RegexTokens` performance test time cost, and report.

## CLARIFICATION

Looks like we are not on the same page. Let me clarify the idea, you are going to review the new idea and update the task.

`IsClosedToken` should stick to single code point version. In the current implementation, when `processExtendedToken` is false it run the state machine, but when `processExtendedToken` it runs call `ScanOpenere` and goes the other way. What I am expecting is that, whenever `processExtendedToken` is either true or false, it should call `Walk` to recognize a token id first. And then only when `processExtendedToken` is true, it continues the work. This is how `IsClosedToken` get rid of `ScanOpener`.

Since `RegexLexerColorizer` is also going to call `Walk` for recognizing the token id, so now both caller get rids of `ScanOpener`, this function should just be removed.

`FindPrefix` will be removed, since it could just be replaced by a loop with `WalkExtended`.

But finally in order to let `IsClosedToken` stay `const`, it should remember `readingBuffer` and `readingLength` before the call, reset both fields, when everything is done both fields are restored, so that calling this function does not affect interal state and that's why `readingBuffer` and `readingLength` is `mutable`.

`BeginExtended` could be removed, it is just two line, and the `CHECK_ERROR` is not needed as caller will check it before calling `ExtendedState` constructor. Just inline them in where the call happens.

The `TFlag` template argument for the last `IsClosedToken` function seems rediculous, if it should be bool, just use bool.

## DETAILS

In the clarification, `Walk` refers to `WalkDFA`, `ScanOpenere` to `ScanOpener`, and `FindPrefix` to `FindPostfix`. The declarations and implementations are in `<VlppRegex repo>/Source/Regex/RegexLexerWalker.h` and `<VlppRegex repo>/Source/Regex/RegexLexerWalker.cpp`. Both `WalkDFA` and `WalkExtended` take one encoded `T` unit per call and advance recognition when a complete Unicode scalar arrives.

### One DFA walk in `IsClosedToken`

1. Keep the bounded overload `const`. Save all six units of its own mutable `readingBuffer` and its `readingLength`, clear the buffer and set the length to zero. A local scope guard can restore both on every exit, including early returns and exception unwinding. Have the string and zero-terminated overloads delegate to this bounded implementation.
2. For either value of `processExtendedToken`, start at `GetStartState()` and use the same `WalkDFA` loop to identify the winning token ID, accepting state and opener end in code units. Include an accepting start state for nullable openers. A token boundary is established when the current token stops or its DFA state has no outgoing transition. On `previousTokenStop`, the returned state may already belong to the next token. Use the last acceptance from before that step. Empty input and a prefix that can still grow remain open.
3. Once the boundary is established, the DFA result is final for an omitted or false flag, an ordinary token, or unrecognized input. Only a true flag and a winning extended token start a postfix search. Resume at the accepted opener end, even if the DFA read further. An empty formatted postfix closes there. Otherwise call `WalkExtended` for each remaining unit through the first complete postfix. Exhausting the supplied length first leaves the token open.

### Enumeration, coloring and postfix construction

- Move whole-input token reading to `RegexTokenEnumerator<T>` in `<VlppRegex repo>/Source/Regex/RegexTokens.cpp`. Its `ReadToken` logic uses `WalkDFA` in place of `PureInterpretor::MatchHead`. At end of input, commit the longest accepted opener. If none was accepted, a nonempty prefix can still yield an incomplete token via `GetRelatedToken` on the state before the stopping scalar.
- In `RegexLexerColorizer_<T>::ColorizeExtendedTokens` in `<VlppRegex repo>/Source/Regex/RegexLexerColorizer.cpp`, recognize the opener ID with `WalkDFA`. Across buffers, preserve the winning state and offset, saved text, postfix progress and pending `Pass` units in `InternalState`. At a buffer boundary the colorizer can report an ordinary accepting fragment when no extended opener is reachable. Only lexers with extensions have a reachability table.
- Remove `ScanOpener` once the colorizer and probe use `WalkDFA`. Replace each `FindPostfix` call with a loop over `WalkExtended` and remove `FindPostfix`, the walker's range-based `ReadToken`, and `WalkScalarExtended`. The enumerator and colorizer still need the encoded width of the first unrecognized scalar for their error paths. Remove `ReadScalar` if those paths obtain the width from the walk and it has no callers.
- Make `regex_internal::DelimiterSearch` a non-template struct. `WalkExtended` decodes all input to `char32_t` before passing it to the search. Store the delimiter as `U32String` and use `char32_t` in `Read` and `AdvanceDelimiterPrefix`. Every `RegexLexerWalker_<TInput>` aliases the same struct as `ExtendedState` and declares it a friend. Remove all four `extern template struct` declarations for the search and their four explicit instantiation definitions.
- Remove `BeginExtended` and its `CHECK_ERROR`. Once `IsExtendedFinalState(finalState)` succeeds, the enumerator, colorizer, `IsClosedToken` and standalone walker clients all construct `ExtendedState(walker, finalState, opener, length)` directly. The search constructor reads the winning token ID from `walker.definition.stateTokens[finalState]` and formats the postfix once from the exact accepted opener using `RegexLexerDefinitionRef::GetExtendedTokenPostfix<char32_t>` in `<VlppRegex repo>/Source/Regex/RegexLexer.cpp`. Keep the invalid-state check on the `WalkExtended` step.
- Template only the constructor on the input code-unit type. It accepts a `const RegexLexerWalker_<TInput>&` and a `const TInput*` opener with a length in those units. Forward-declare the walker before `DelimiterSearch` in the walker header. If the constructor is defined in the walker source file, explicitly instantiate it for `wchar_t`, `char8_t`, `char16_t` and `char32_t` inputs. The walker and opener are needed only during construction. The search owns its formatted delimiter, and copies share its prefix table while advancing independently.

### Public overloads and XML comments

- Give the zero-terminated pointer overload the ordinary signature `IsClosedToken(const T* input, bool processExtendedToken) const`. Remove `TFlag`, its constraint, and the explicit `IsClosedToken<bool>` declarations and definitions for all four encodings. On x64, `IsClosedToken(ptr, 3)` would be ambiguous between conversion to `vint` and conversion to `bool`. To preserve the documented two-argument integer-length calls, a header overload for integral lengths other than `bool` and `vint` can forward to `IsClosedToken(ptr, static_cast<vint>(length), false)`. A `vint` length and a literal `bool` each select their own overload directly.
- Add XML summaries and return values to `HasExtendedTokens()` and `GetFinalToken(state)`. The first reports whether the lexer definition contains any token with a trailing replacer. Document the second method's `state` parameter and its return of the selected token ID for an accepting state or `-1` for a nonaccepting or invalid state. A nonaccepting prefix can still have a related token.

## VERIFICATION

### Closed-token probes

Inspect the bounded implementation for one `WalkDFA` loop shared by both modes. With the comment and number definitions in `<VlppRegex repo>/Test/Source/ColorizerCommon.h`, check the following results. The omitted flag has the same result as `false`.

| Input | DFA only | Process extended tokens |
| --- | --- | --- |
| Empty input | Open | Open |
| `/*` or `/*x*` | Closed | Open |
| `/*x*/` or `/*x*/7` | Closed | Closed |
| `7` | Open | Open |
| `7!` or unrecognized `@` | Closed | Closed |

- With extended opener `(?a|abbbz)`, postfix `b`, and ordinary tokens `b` and `!`, enumeration of `abb` yields `ab`, then `b`. On a nonterminated buffer containing `abb!`, the extended probe is open at length 3 and closed at length 4. The first `b` closes the accepted opener after lookahead rules out the longer alternative.
- Pause a UTF-8 and a UTF-16 walk partway through a supplementary scalar. Copy the walker and any active search as a control. Probe the original with ASCII input that overwrites the pending units, then finish the scalar on both copies. Repeat for both flag values and for open and closed results. Compare the DFA state and token ID for `WalkDFA` and the completion unit and matched prefix for `WalkExtended`.
- On x64 exercise a terminated pointer with each boolean literal, an `ObjectString<T>` with an omitted flag, and a nonterminated buffer with both `vint` and plain `int` two-argument bounds. Compare the bounded results with the explicit three-argument calls. Include `IsClosedToken(nullptr, 0, true)`.

### Enumeration, coloring and callbacks

- In `<VlppRegex repo>/Test/Source/TestLexerExtended.cpp`, replace the direct `BeginExtended` calls with the public `ExtendedState` constructor and migrate the `WalkScalarExtended` assertions. Pass the same walker and accepting state with the two distinct opener slices `R"x(` and `R"y(`. Only the first search should close on `)x"`, and the second should still close on `)y"`. Verify that all four walker input types expose the same concrete `ExtendedState`. Use the existing captured supplementary-character cases to compile, link and exercise its constructor for all four definition encodings paired with all four input encodings. Also check copied search positions, empty and overlapping postfixes, and rejection of a non-extended state by `WalkExtended`. Check for stale references to removed members and template instantiations.
- Check both enumeration and `ReadToEnd`. With ordinary tokens `ABC` and `😀`, `AB😀` yields incomplete `AB` followed by a complete token at offset 2, of length 4 in UTF-8 or 2 in UTF-16. The existing `AB` and `AB!` cases check that only the ordinary definition invokes `extendProc` for incomplete `AB`. Reuse the cases for empty postfixes, nullable openers, equal-length ties, merged errors, callback edits and cloned lookahead. Check token IDs, completeness and source spans.
- Using the shared comment definitions, enumeration of `/*x` yields an unrecognized `/`, punctuation `*`, and identifier `x`. In `<VlppRegex repo>/Test/Source/TestColorizerExtended.cpp`, colorize `/*x`, an empty buffer, then `*/7`. The comment callback receives `/*x*/` once. The last buffer colors two comment units and one number. Exercise saved and restored states for split openers, overlapping postfixes and `Pass`. After implementation, build and run Debug x64 as described in `<VlppRegex repo>/Project.md` and check the test summary and leak output.

### Release x64 timing

1. Before editing source, build from `<VlppRegex repo>/Test/UnitTest` with `<VlppRegex repo>/.github/Scripts/copilotBuild.ps1` and `-Configuration Release -Platform x64`. Run `<VlppRegex repo>/.github/Scripts/copilotExecute.ps1` ten times in succession with `-Mode UnitTest -Executable UnitTest -Configuration Release -Platform x64`.
2. After each run, verify the passing summary and record `Running RegexTokens on GacUI.cpp uses: <N> milliseconds.` from `<VlppRegex repo>/.github/Scripts/Execute.log` before the next run replaces it. Each value covers 100 traversals in `<VlppRegex repo>/Test/Source/TestPerformance.cpp`, with 703,318 tokens checked per traversal.
3. After implementation, rebuild and repeat the ten runs on the same machine with the same fixture and test selection. Report all 20 totals in milliseconds, both medians, and the change in median in milliseconds and percent. A positive change means enumeration took longer.

## REVIEW COMMENTS

# UPDATES

# TEST [CONFIRMED]

Use the full Release x64 suite and its `<VlppRegex repo>/Test/Resources/GacUI.cpp` fixture for ten consecutive runs before changing source and ten after the refactor. Check the file and case totals and capture the enumeration time from each completed log. Compare the two medians for 100 traversals of 703,318 tokens each.

Check closed-token results for both modes, nullable openers, DFA lookahead past the winning opener, integer bounds, and zero-terminated strings. Interrupt UTF-8 and UTF-16 DFA and postfix walks partway through a supplementary scalar. Compare a probed walker to an untouched copy for open and closed ASCII inputs in both modes.

Check the public search constructor across all 16 definition/input encoding pairs, two different captured tags at one accepting state, independent copies, empty and overlapping delimiters, and rejection of an ordinary state by the postfix step. Verify IDs, source-unit spans and completion through both enumeration and ReadToEnd, including an incomplete prefix followed by a supplementary scalar. Exercise the existing split-comment callback, saved colorizer states, Pass, merged errors and cloned lookahead tests. Inspect the Debug x64 summary and leak output and check the source for obsolete range operations.

The original Debug test run failed the new construction check for an extended search from a walker, accepting state, opener and length. Source inspection also found two recognition paths in the bounded probe, a separate call to `PureInterpretor::MatchHead` in enumeration and a range-based postfix loop in `<VlppRegex repo>/Source/Regex/RegexLexerWalker.cpp`.

# PROPOSALS

- No.1 Use the encoded-unit walker for DFA and postfix recognition [CONFIRMED]

## No.1 Use the encoded-unit walker for DFA and postfix recognition

Keep the last accepting state and its source-unit offset while walking an opener. A stopping transition may already belong to the next token. Enumeration commits the last acceptance at EOF, while probing waits for a boundary and coloring saves a viable prefix for the next buffer. All three start the postfix search at the winning offset. The formatted UTF-32 delimiter and its prefix table belong to the search, so copied searches can share storage and advance independently.

### CODE CHANGE

`RegexTokenEnumerator<T>::ReadToken` in `<VlppRegex repo>/Source/Regex/RegexTokens.cpp` records the longest accepted opener, the prefix before a failed transition and the first scalar's encoded width. It resolves incomplete tokens and missing postfixes before the existing callback and lookahead handling.

`RegexLexerColorizer_<T>::ColorizeExtendedTokens` in `<VlppRegex repo>/Source/Regex/RegexLexerColorizer.cpp` records the accepting state and offset as it walks. It retains the first scalar's width when an opener spans calls, reports ordinary fragments when an extension is out of reach and replays lookahead from the accepted end. The colorizer snapshot holds the pending opener, postfix progress, saved text and partial `Pass` units.

The bounded `IsClosedToken` in `<VlppRegex repo>/Source/Regex/RegexLexerWalker.cpp` saves and restores the entire decoder buffer and length on scope exit. Both modes walk the same DFA loop. At a boundary, extended mode searches from the accepted opener when it selects an extended token. The ordinary boolean pointer overload and integral-length forwarding overload are declared in `<VlppRegex repo>/Source/Regex/RegexLexerWalker.h`, alongside the XML documentation for `HasExtendedTokens` and `GetFinalToken`.

`regex_internal::DelimiterSearch` in the walker header owns a UTF-32 delimiter formatted from the exact opener. Its constructor is instantiated for the four input encodings. Each copy has its own prefix position and shares the immutable prefix table. The range-scanning methods, scalar postfix overload and old template instantiations were removed.

In the first Release build of the refactor, enumeration took a median of 3,836.5 ms over ten runs. The shared decoder now returns an ASCII scalar directly whenever its buffer is empty.

### CONFIRMED

With the shared comment and number definitions, both probe modes left empty input and `7` open and closed `7!` and `@`. DFA-only mode closed at `/*`. Extended mode waited for the first `*/`. For the competing `a` and `abbbz` openers, the extended probe stayed open at `abb`, closed at `abb!` and found the delimiter in lookahead. Enumeration at EOF returned `ab` followed by `b`. The bounded and terminated overloads selected the expected mode for `int`, `vint` and boolean arguments on x64.

An interrupted UTF-8 or UTF-16 walk finished at the same DFA state and token ID as an untouched copy after each open and closed probe. The postfix controls completed on the same unit with the same matched prefix. The UTF-16 test also resumed after a probe threw on an invalid surrogate pair. The constructor compiled and ran for all 16 definition/input encoding pairs. Two raw-string opener slices at the same accepting state produced distinct delimiters. Copied searches shared the prefix table, advanced independently and stopped at the first overlapping match.

Both enumeration entry points returned incomplete `AB` followed by the supplementary token at offset 2 with length 4 in UTF-8 and 2 in UTF-16. The existing callbacks, cloned lookahead and merged-error tests passed. Parsing `/*x` returned the unrecognized slash, punctuation and identifier. Coloring the same input, an empty buffer and then `*/7` delivered the complete comment once and colored the last buffer as two comment units and one number. Saving and restoring partial `Pass` input also preserved the supplementary scalar when an opener completed or failed.

Debug x64 passed all 359 cases in 14 files. Its log ended with the passing summary and contained no CRT leak dump. Both final x64 builds reported zero warnings and zero errors. A search of the library source and its tests found no references to the removed walker methods or old template instantiations.

#### Release x64 timing

Each row gives the total milliseconds for 100 traversals of `<VlppRegex repo>/Test/Resources/GacUI.cpp`. The benchmark checked 703,318 tokens on every traversal. Both series used the same machine, full test selection and fixture (SHA-256 `cbc2982b9b9a0fe899beef61db88c4264756719601fdd15d79daf7a3cbb320a1`). Each of the 20 runs passed 362 of 362 cases in 15 files. An initial incremental baseline build exited during a unit test before producing a timing. Both measured builds were clean rebuilds.

| Run | Before (ms) | After (ms) |
| ---: | ---: | ---: |
| 1 | 3,108 | 3,453 |
| 2 | 2,996 | 3,439 |
| 3 | 3,027 | 3,427 |
| 4 | 3,061 | 3,312 |
| 5 | 3,154 | 3,356 |
| 6 | 3,169 | 3,367 |
| 7 | 3,082 | 3,318 |
| 8 | 3,175 | 3,445 |
| 9 | 3,096 | 3,272 |
| 10 | 4,104 | 3,427 |
| **Median** | **3,102** | **3,397** |

Enumeration took **295 ms longer (+9.51%)** at the median. The direct ASCII path reduced the intermediate refactor's median by 439.5 ms.
