# !!!INVESTIGATE!!!

# PROBLEM DESCRIPTION

In previous `TODO_TASK[234]?.cpp` a new feature is introduced, but `RegexLexerWalker` and `RegexTokens` duplicated the implementation.
I would like you to make `RegexTokens` to use `RegexLexerWalker` so that all lexical analyzing algorithm details belong to `RegexLexerWalker`.
Before and after the work, you should run Release|x64 for 10 times, and remember the `RegexTokens` performance test time cost, and report.

## DETAILS

The trailing-delimiter feature comes from `<VlppRegex repo>/TODO_TASK2.md`. The refactor in `<VlppRegex repo>/TODO_TASK3.md` moved incremental recognition into the walker. Whole-input recognition still lives in `RegexTokenEnumerator<T>::Next` in `<VlppRegex repo>/Source/Regex/RegexTokens.cpp`.

- Have the enumerator ask `RegexLexerWalker_<T>` to recognize one token from the remaining input. Put DFA matching, related-final-state recovery, postfix matching and the one-scalar error fallback behind that operation. Share the walker's existing `BeginExtended`, `FindPostfix` and scalar decoding. The enumerator applies the caller's callback, combines adjacent `-1` spans, caches lookahead and fills in the token's source coordinates.
- At end of input, choose the longest accepted opener, with definition order breaking ties. If no opener was accepted but a nonempty prefix reached a state with a related token, return that prefix with `completeToken == false`. The walker's whole-input operation can reuse `PureInterpretor::MatchHead` on the original buffer to recover the state and length before a failed transition. If sharing the incremental `ScanOpener` in `<VlppRegex repo>/Source/Regex/RegexLexerWalker.cpp`, resolve `Pending` at end of input and guard access to `canReachExtension`, which is empty for pure-only lexers.
- Start the postfix search at the end of the winning opener, even if the DFA read further. Include the first complete literal postfix in the token. An empty formatted postfix closes at the opener. If the postfix is missing or the combined length is zero, emit the first Unicode scalar at the token start as unrecognized and retry at the next scalar.
- For `extendProc`, pass the original token pointer and absolute code-unit offset, with buffer length `-1`, `completeText == true` and a null `interTokenState`. An ordinary token is eligible even when incomplete. An extended token is eligible only after its postfix completes. Honor the callback's ID, length and completion flag before caching a token or advancing past it.
- Both `CreateEnumerator` and `ReadToEnd` use the same enumerator. The walker header already includes `<VlppRegex repo>/Source/Regex/RegexTokens.h`. The collection can keep its borrowed definition and the enumerator can hold a walker by value in its implementation file. This lets an enumerator created from a temporary token collection continue while the lexer and input string are alive.

## VERIFICATION

### Release x64 timing

1. Before editing the implementation, build once from `<VlppRegex repo>/Test/UnitTest` with `<VlppRegex repo>/.github/Scripts/copilotBuild.ps1` and `-Configuration Release -Platform x64`. Run `<VlppRegex repo>/.github/Scripts/copilotExecute.ps1` ten times in succession with `-Mode UnitTest -Executable UnitTest -Configuration Release -Platform x64`.
2. After each run, check the passing test summary and record the value from `Running RegexTokens on GacUI.cpp uses: <N> milliseconds.` in `<VlppRegex repo>/.github/Scripts/Execute.log` before the next run replaces it. Each value is the total for 100 traversals in `<VlppRegex repo>/Test/Source/TestPerformance.cpp`, which checks 703,318 tokens on every traversal.
3. After the refactor, rebuild and repeat those ten runs on the same machine with the same fixture, test selection and pass count. Report all ten before and ten after totals in milliseconds, both medians, and the change in median in milliseconds and percent. A positive change means enumeration took longer.

### Token behavior

- Exercise both enumeration and `ReadToEnd`. With ordinary tokens `ABC` and `!`, both `AB` and `AB!` yield an incomplete `AB` of length two. In the second input, `!` starts at offset two. Repeat with postfix `end` on `ABC`. Only the ordinary definition calls `extendProc` for the incomplete `AB`. Also check that a pure-only `/d+` yields a complete token for `7` at end of input.
- Give opener `(?a|abbbz)` the postfix `b`, followed in definition order by ordinary tokens `b` and `!`. Input `abb!` must yield `ab`, `b`, `!`. The first `b` closes the extension even though the DFA already looked past it.
- With the existing comment definition, parsing `/*x` yields an unrecognized `/`, punctuation `*`, and identifier `x`. Colorizing the same prefix keeps the comment open. A subsequent buffer containing `*/7` closes the comment and starts a number.
- Reuse the cases in `<VlppRegex repo>/Test/Source/TestLexerExtended.cpp` for equal-length ties, overlapping and missing postfixes, nullable openers, empty postfixes, serialized definitions and all four input encodings. Check IDs, completeness, original buffer pointers, code-unit spans, inclusive row and column endpoints, and `codeIndex`. Exercise a callback that consumes the next character, a discard predicate on the resulting ID, and a cloned enumerator with a cached next token.
- After implementation, build and run Debug x64 as described in `<VlppRegex repo>/Project.md`. Check the lexer, walker, colorizer and callback suites, the passing summary and the Debug leak report.

## REVIEW COMMENTS

# UPDATES

# TEST [CONFIRMED]

Use the same Release x64 fixture, benchmark, and complete unit-test selection on both sides of the change. Run each build ten times in succession and capture the suite summary and the RegexTokens total from the log after every run. Each total covers 100 passes of 703,318 tokens. Compare the two sample medians.

Exercise both token collection entry points on incomplete ordinary and extended openers at EOF and before punctuation, a pure number at EOF, and a delimiter within DFA lookahead. Check that callback edits survive lookahead, cloning and filtering, including the original buffer pointer and inclusive source coordinates. Reuse the existing suites for overlapping, empty and missing delimiters, nullable openers, tie ordering, serialized definitions, Unicode scalar boundaries and incremental coloring of a split comment. Verify the final Debug x64 suite and inspect the log for leaks.

Source inspection confirmed that `RegexTokenEnumerator<T>::Next` in `<VlppRegex repo>/Source/Regex/RegexTokens.cpp` recognized DFA prefixes, formatted and searched a second delimiter in input code units, and decoded errors independently. The existing walker already performs scalar-based delimiter matching for incremental clients. The baseline passed all 362 cases in 15 files on every run, including the new whole-input checks. The Release x64 build reported zero warnings and errors.

# PROPOSALS

- No.1 Recognize one whole-input token in the walker [CONFIRMED]

## No.1 Recognize one whole-input token in the walker

Use `PureInterpretor::MatchHead` from `<VlppRegex repo>/Source/Regex/RegexPure.cpp` to obtain the longest accepted opener or the last viable nonempty prefix. For an accepted extended opener, give the walker's existing delimiter search the suffix starting at the accepted boundary. Resolve a missing or zero-length match with the walker's bounded scalar decoder. Return callback eligibility with the recognition result so that the enumerator can apply the callback before merging errors, saving lookahead, or advancing.

### CODE CHANGE

`RegexLexerWalker_<T>::ReadToken` in `<VlppRegex repo>/Source/Regex/RegexLexerWalker.cpp` recognizes one token and returns its callback eligibility. It uses the DFA's accepted or related final state, runs `BeginExtended` and `FindPostfix` from the accepted boundary, and uses `ReadScalar` for the fallback width. The delimiter search and its template instantiations moved into the walker header and implementation.

Each `RegexTokenEnumerator<T>` in `<VlppRegex repo>/Source/Regex/RegexTokens.cpp` owns a walker by value. Its `Next` method supplies the absolute code-unit offset, applies the callback, combines adjacent errors, caches lookahead and assigns inclusive source coordinates. Both collection entry points use this enumerator.

### CONFIRMED

Both enumeration and `ReadToEnd` returned an incomplete two-unit `AB` at EOF and before `!`. The ordinary definition invoked the callback for that prefix and the extended definition skipped it. A pure number closed at EOF. On `abb!`, the first `b` closed the extended token and left the second `b` and `!` for the next two tokens.

Parsing `/*x` returned three spans. Incremental coloring kept the comment open through an empty buffer, closed it at `*/` and recognized the following number. The lexer tests checked delimiter overlap, missing and empty postfixes, nullable openers, definition-order ties and serialization. All four input encodings preserved original buffer pointers, code-unit spans, inclusive row and column endpoints, completion flags and `codeIndex`.

A callback consumed the `!` following a comment and changed both the token ID and its completion flag. An enumerator created from a temporary collection and its clone returned that cached token with the same fields. The callback ran once for the shared lookahead, and the discard predicate removed the changed ID in a separate traversal.

Debug x64 passed all 359 cases across 14 files, including the lexer, walker, colorizer and callback suites. The log ended with the passing summary and contained no CRT leak dump. Both final x64 builds reported zero warnings and errors.

#### Release x64 timing

All 20 full-suite runs passed 362 of 362 cases across 15 files. Each number below is the total in milliseconds for 100 traversals of `<VlppRegex repo>/Test/Resources/GacUI.cpp`, with 703,318 tokens checked on every traversal. Both series used the same machine, benchmark and fixture (SHA-256 `cbc2982b9b9a0fe899beef61db88c4264756719601fdd15d79daf7a3cbb320a1`).

| Run | Before (ms) | After (ms) |
| ---: | ---: | ---: |
| 1 | 2,982 | 3,001 |
| 2 | 2,851 | 3,117 |
| 3 | 2,928 | 3,112 |
| 4 | 2,933 | 3,078 |
| 5 | 3,054 | 3,119 |
| 6 | 3,044 | 3,100 |
| 7 | 3,036 | 3,134 |
| 8 | 2,972 | 3,108 |
| 9 | 2,945 | 3,096 |
| 10 | 2,957 | 3,141 |
| **Median** | **2,964.5** | **3,110** |

The median increased by **145.5 ms (+4.91%)**.
