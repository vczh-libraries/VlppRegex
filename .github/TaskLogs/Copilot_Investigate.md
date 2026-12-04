# !!!INVESTIGATE!!!

# PROBLEM DESCRIPTION

After doing [TODO_TASK6.md](TODO_TASK6.md) , you can find the performance test for `RegexTokens` and `RegexLexerColorizer` is about 10% slower. This task does not require pushing any actualy fix, but you are going to figure out, which reason contributes maximum.

One of my idea is that, although `RegexTokens` is using `RegexLexerWalker::Walk` directly. But what if we only use `RegexLexerWalker` for the extended token delimiter searching, but ordinary tokens are recognized by running the automaton directly? Compare the current implementation and the "my idea", by running release|x64 10 times and see how much it improves. Do not discard the code, commit it but just not push

# UPDATES

# TEST [CONFIRMED]

Run the complete Release x64 suite ten times on commit `94206f3` and ten times with direct DFA recognition. Record both timings and the passing summary from every run. Each timing in `<VlppRegex repo>/Test/Source/TestPerformance.cpp` covers 100 traversals of `<VlppRegex repo>/Test/Resources/GacUI.cpp`. Enumeration checks 703,318 tokens per traversal. Coloring processes each line and passes its line ending separately. Compare the median elapsed times in milliseconds, using the current implementation as the denominator for the percentage saved.

Use a third Release x64 build to measure direct DFA transitions with the current incremental UTF decoder. This separates the change in transition and acceptance handling from the change in decoding contiguous input. Keep the same fixture, benchmark, postfix search, callbacks and build settings across all three builds. Verify the final implementation with the Debug x64 suite and its leak check.

To attribute the original regression, build the last pre-refactor revision, `58a1548`, and a control that combines its token and opener recognition with the current postfix search. Run the builds in interleaved rounds to reduce the effect of changes in machine load. The difference between the control and the current walker measures the cost of changing prefix recognition with the same postfix implementation.

# PROPOSALS

- No.1 Recognize token prefixes directly in the DFA [CONFIRMED]

## No.1 Recognize token prefixes directly in the DFA

At a failed DFA transition, the incremental walker can try the same scalar from the start state. A caller scanning a buffer already knows where the longest accepted prefix ends and replays lookahead from there. It only needs the winning token ID once. Compare a scan that takes a single transition per scalar and records accepting states with the current incremental walker.

### CODE CHANGE

`RegexTokenEnumerator<T>::ReadToken` in `<VlppRegex repo>/Source/Regex/RegexTokens.cpp` and `RegexLexerColorizer_<T>::ColorizeExtendedTokens` in `<VlppRegex repo>/Source/Regex/RegexLexerColorizer.cpp` call `PureInterpretor::Transit` for each scalar. They record the most recent accepting state and source-unit offset, then look up the winning token ID once. A failed transition leaves lookahead for the next token or the delimiter. The colorizer preserves the accepting checkpoint and buffered text across lines. Its ordinary-only path also calls the automaton directly and retains the restart needed to continue a saved fragment.

Commit `a017cfd` runs these transitions with the existing incremental decoder. The proposed implementation reads a complete scalar from the bounded input with `regex_internal::ReadScalar` in `<VlppRegex repo>/Source/Regex/RegexCharReader.h`. Both versions construct the same `ExtendedState` and call `RegexLexerWalker_<T>::WalkExtended` to search for a formatted postfix.

The historical control at `c185b67` on local branch `codex/task6-opener-control` restores the pre-refactor `PureInterpretor::MatchHead` path for enumeration and `ScanOpener` for coloring. It uses the current delimiter construction and `WalkExtended` in both consumers.

### CONFIRMED

Ordinary token and opener recognition accounts for the largest measured part of the TODO_TASK6 regression on `GacUI.cpp`. Keeping the walker for postfix searches and running the prefix DFA directly reduced the median enumeration time by **1,344 ms (40.2%)** and the median coloring time by **1,175 ms (36.9%)**. The proposed build finished both benchmarks faster in every round.

#### Attribution

| Change between builds | RegexTokens median change | RegexLexerColorizer median change |
| --- | ---: | ---: |
| Pre-TODO_TASK6 to old prefix scanners with current postfix handling | −36.5 ms | +10 ms |
| Old prefix scanners to the current walker, keeping current postfix handling | +278 ms | +405 ms |
| Total pre-TODO_TASK6 to current walker | +241.5 ms (+7.8%) | +415 ms (+15.0%) |

For coloring, changing how prefixes are recognized accounts for 405 of the 415 ms regression. For enumeration, the 278 ms prefix penalty exceeds the 241.5 ms net regression because the other changes together saved 36.5 ms. The first row includes the other refactor changes exercised by the benchmark, including postfix construction, searching and the colorizer’s single-unit input handling.

With the current incremental UTF decoder still in place, direct transitions saved 1,358 ms for enumeration and 1,078.5 ms for coloring. Switching that build to bounded scalar decoding added 14 ms for enumeration and saved a further 96.5 ms for coloring. The enumeration difference went in both directions across rounds. Most of the savings came from dropping the streaming walker’s per-scalar transition and acceptance bookkeeping. The comparison times the speculative restarts and repeated token-ID lookups together.

#### Walker operations and output equivalence

One separate, instrumented traversal of the same fixture produced 703,318 tokens. Only 706 were extended tokens, all block comments. The colorizer emitted 702,837 spans across 85,256 lines. Counts below are from the current walker in `<VlppRegex repo>/Source/Regex/RegexLexerWalker.cpp`.

| Consumer | Calls to `WalkDFA` | Retries from the DFA start state | Token-ID lookups inside the scalar walk | Calls to `WalkExtended` |
| --- | ---: | ---: | ---: | ---: |
| Enumeration | 4,103,584 | 703,317 | 3,873,465 | 128,642 |
| Coloring | 4,034,880 | 634,613 | 3,804,761 | 128,642 |

Enumeration performed 703,317 speculative restarts while emitting 703,318 tokens. On an ordinary token boundary, the enumerator reads the lookahead again when it scans the next token. After an extended opener, the delimiter search resumes at the accepted opener end. The proposed implementation stops at the failed transition and resolves the winning token ID from the recorded accepting state. Each consumer still made 128,642 postfix calls.

The instrumented current and proposed builds produced byte-identical streams of all ten token fields (buffer positions encoded as offsets) and every color callback’s line, start, length and token ID. The 56,265,440-byte token stream had SHA-256 `6ebcbe29d6c0024268da04ec9df6ce6efc6ef876e22d61c9b1c43178cae580a7`. The 22,490,784-byte color stream had SHA-256 `48d6883074f4ed14dc004dd566bf3dac24de8145df1e8708a414f6f810598194`. Both instrumented suites passed 363 of 363 cases. Local commit `74d8715` on `codex/lexer-benchmark-trace` preserves this separate check.

#### Release x64 measurements

The five builds used the same MSVC Release x64 configuration, Intel Core Ultra 5 226V, benchmark source and fixture (SHA-256 `cbc2982b9b9a0fe899beef61db88c4264756719601fdd15d79daf7a3cbb320a1`). Each binary was built from scratch with `<VlppRegex repo>/.github/Scripts/copilotBuild.ps1` and run as `UnitTest.exe` with `<VlppRegex repo>/.github/Scripts/copilotExecute.ps1`. Each of ten rounds ran every binary once, serially, and each binary occupied each position twice. All 50 runs passed 362 of 362 cases in 15 files. Every cell reports milliseconds for 100 traversals.

**RegexTokens**

| Round | Current walker | Proposed direct DFA | Direct DFA, incremental UTF | Old prefixes, current postfix | Before TODO_TASK6 |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 3,316 | 1,992 | 2,029 | 3,059 | 3,033 |
| 2 | 3,382 | 2,012 | 1,975 | 3,008 | 3,109 |
| 3 | 3,355 | 2,000 | 1,998 | 3,178 | 3,156 |
| 4 | 3,336 | 1,993 | 2,017 | 3,093 | 3,099 |
| 5 | 3,357 | 2,010 | 1,973 | 3,053 | 3,140 |
| 6 | 3,438 | 1,969 | 2,014 | 3,043 | 3,166 |
| 7 | 3,298 | 1,963 | 1,991 | 3,079 | 3,051 |
| 8 | 3,333 | 2,035 | 1,967 | 3,078 | 3,068 |
| 9 | 3,386 | 2,063 | 1,974 | 3,014 | 3,141 |
| 10 | 3,311 | 2,003 | 1,984 | 3,076 | 3,045 |
| **Median** | **3,345.5** | **2,001.5** | **1,987.5** | **3,067.5** | **3,104** |

**RegexLexerColorizer**

| Round | Current walker | Proposed direct DFA | Direct DFA, incremental UTF | Old prefixes, current postfix | Before TODO_TASK6 |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 3,172 | 1,991 | 2,102 | 2,780 | 2,677 |
| 2 | 3,505 | 2,002 | 2,206 | 2,822 | 2,803 |
| 3 | 3,251 | 2,433 | 2,111 | 2,766 | 2,808 |
| 4 | 3,263 | 2,015 | 2,130 | 2,771 | 2,778 |
| 5 | 3,280 | 2,062 | 2,060 | 2,738 | 2,773 |
| 6 | 3,162 | 1,955 | 2,104 | 2,782 | 2,761 |
| 7 | 3,124 | 2,009 | 2,126 | 2,809 | 2,769 |
| 8 | 3,184 | 1,980 | 2,079 | 2,791 | 2,756 |
| 9 | 3,116 | 2,013 | 2,156 | 2,750 | 2,752 |
| 10 | 3,188 | 2,064 | 2,074 | 2,784 | 2,793 |
| **Median** | **3,186** | **2,011** | **2,107.5** | **2,781** | **2,771** |

An earlier sequence of ten runs per build in the main checkout gave medians of 4,205 ms and 4,111.5 ms for the current walker, and 1,988 ms and 2,139 ms for the incremental-UTF direct DFA control. Those builds ran in separate groups. The figures used for attribution above all come from the clean, interleaved builds.

The final main-checkout Release x64 suite also passed 362 of 362 cases in 15 files. Debug x64 passed 359 of 359 cases in 14 files, and its log ended with the passing summary with no CRT leak dump. Both main-checkout builds reported zero warnings and errors. The isolated builds reported MSBuild’s temporary-directory warning MSB8029.
