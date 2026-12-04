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
- Remove `BeginExtended` and its `CHECK_ERROR`. At each search start, check the winning state with `IsExtendedFinalState` and construct `ExtendedState(id, postfix)` directly. Format the postfix once from the exact accepted opener with `RegexLexerDefinitionRef::GetExtendedTokenPostfix<char32_t>` in `<VlppRegex repo>/Source/Regex/RegexLexer.cpp`. The enumerator and colorizer are friends of the walker. A standalone walker caller cannot access its protected definition. A public read-only query for the formatted postfix lets that caller use the same direct constructor for capture-derived delimiters. The invalid-state check in `WalkExtended` applies to the stepping call.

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

- In `<VlppRegex repo>/Test/Source/TestLexerExtended.cpp`, migrate the direct `BeginExtended` and `WalkScalarExtended` uses. With raw-string openers `R"x(` and `R"y(` reaching the same accepting state, construct two searches from their actual formatted postfixes. Only the first should close on `)x"`. Also cover empty and overlapping postfixes, rejection of a non-extended state by `WalkExtended`, and a captured supplementary character in all four input encodings. Check for stale references to removed members and template instantiations.
- Check both enumeration and `ReadToEnd`. With ordinary tokens `ABC` and `😀`, `AB😀` yields incomplete `AB` followed by a complete token at offset 2, of length 4 in UTF-8 or 2 in UTF-16. The existing `AB` and `AB!` cases check that only the ordinary definition invokes `extendProc` for incomplete `AB`. Reuse the cases for empty postfixes, nullable openers, equal-length ties, merged errors, callback edits and cloned lookahead. Check token IDs, completeness and source spans.
- Using the shared comment definitions, enumeration of `/*x` yields an unrecognized `/`, punctuation `*`, and identifier `x`. In `<VlppRegex repo>/Test/Source/TestColorizerExtended.cpp`, colorize `/*x`, an empty buffer, then `*/7`. The comment callback receives `/*x*/` once. The last buffer colors two comment units and one number. Exercise saved and restored states for split openers, overlapping postfixes and `Pass`. After implementation, build and run Debug x64 as described in `<VlppRegex repo>/Project.md` and check the test summary and leak output.

### Release x64 timing

1. Before editing source, build from `<VlppRegex repo>/Test/UnitTest` with `<VlppRegex repo>/.github/Scripts/copilotBuild.ps1` and `-Configuration Release -Platform x64`. Run `<VlppRegex repo>/.github/Scripts/copilotExecute.ps1` ten times in succession with `-Mode UnitTest -Executable UnitTest -Configuration Release -Platform x64`.
2. After each run, verify the passing summary and record `Running RegexTokens on GacUI.cpp uses: <N> milliseconds.` from `<VlppRegex repo>/.github/Scripts/Execute.log` before the next run replaces it. Each value covers 100 traversals in `<VlppRegex repo>/Test/Source/TestPerformance.cpp`, with 703,318 tokens checked per traversal.
3. After implementation, rebuild and repeat the ten runs on the same machine with the same fixture and test selection. Report all 20 totals in milliseconds, both medians, and the change in median in milliseconds and percent. A positive change means enumeration took longer.

## REVIEW COMMENTS
