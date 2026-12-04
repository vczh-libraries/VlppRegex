# !!!INVESTIGATE!!!

# PROBLEM DESCRIPTION

- Make a new performance test:
  - `TestPerformance.cpp`, and move the performance test from `TestRegex.cpp` to here. Test cases here will only be activated when `NDEBUG`.
  - Do a one time copy from `GacUI\Release\GacUI.cpp` to `VlppRegex\Test\Resources\GacUI.cpp`, it could be accessed by `GetTestResourcePath` in the unit test.
  - Make up a C++ tokenizer, perform `RegexTokens` and `RegexLexerColorizer` on it. Leave optional callbacks null and use an empty function for any required callback. Measure the time to reach the end.
  - For `RegexTokens`, read the file into a string, and then begin the timer, call the enumerator to the end and stop the timer, do not collect tokens so that storing them won't be a noise.
  - For `RegexLexerColorizer`, read the file into a string and prepare only the line ranges. Start the timer, colorize each line and stop the timer.
    - Record each line's start and length in an `Array` of `const wchar_t*` and `vint` pairs.
    - Each range will be passed to the colorizer as a line.
  - To make sure the token definition is good, you can store tokenizer results in `VlppRegex\Test\Output` and verify the file content. But once the verification is done, you are going to delete this file, and do not keep any code about it in the unit test. GacUI.cpp is a huge file, I would expect for nearly one million tokens.

## DETAILS

- Move the `FindRows` helper and the `Test performance` case from `<VlppRegex repo>/Test/Source/TestRegex.cpp` into `<VlppRegex repo>/Test/Source/TestPerformance.cpp`, preserving both calls to `FindRows`. Guard the benchmark helpers and `TEST_FILE` with `NDEBUG`. Register the new source in `<VlppRegex repo>/Test/UnitTest/UnitTest/UnitTest.vcxproj` and its `.filters` file.
- Copy `<GacUI repo>/Release/GacUI.cpp` once and commit `<VlppRegex repo>/Test/Resources/GacUI.cpp` as test data. Load the local copy through `FilePath(GetTestResourcePath()) / L"GacUI.cpp"` and `File::ReadAllTextByBom`. Check that the read succeeded and the `WString` is nonempty before starting either timer.
- Use the same ordered C++ token definitions for both measurements. Cover identifiers, numbers, whitespace, escaped string and character literals (including wide literals), line and block comments, operators and punctuation such as `::`, `->` and `#`. The raw-string and block-comment definitions in `<VlppRegex repo>/Test/Source/ColorizerCommon.h` show how to recognize those tokens without an extension callback.
- **Token enumeration.** Construct the lexer, call `lexer.Parse(input)` with its defaults and create the enumerator before starting the timer. Time `Next()` through its first `false`. A scalar count records the number of tokens visited without copying token text or building a collection.
- **Line coloring.** Keep the input `WString` alive and prepare an `Array<Pair<const wchar_t*, vint>>` of line starts and lengths. Create one `RegexLexerColorizer` before timing. Call `Colorize(start, length)` on each line body, including empty lines. Feed each line's actual terminator to `Pass` in source order, once for LF or CR and twice for CRLF. Process a final unterminated line through its last code unit.
- `RegexLexerColorizer::Colorize` in `<VlppRegex repo>/Source/Regex/RegexLexerColorizer.cpp` calls `colorizeProc` directly when it reports a span. Construct the colorizer with `lexer.Colorize(RegexProc{.colorizeProc = [](void*, vint, vint, vint) {}})`. The empty function discards the spans. `extendProc`, `deleter` and `argument` default to null.
- **Timing output.** Follow the existing `Regex::TestHead` case. Take `DateTime::LocalTime()` readings around each traversal and subtract their `osMilliseconds` values. After the timer stops, print the difference using `i64tow(ms)` and `unittest::UnitTest::PrintMessage` with `unittest::UnitTest::MessageKind::Info`. Use `Running RegexTokens on GacUI.cpp uses: <N> milliseconds.` and `Running RegexLexerColorizer on GacUI.cpp uses: <N> milliseconds.` so each measurement is identifiable in the log.

## VERIFICATION

1. Compare the fixture with the source at copy time. During the one-time tokenizer check, verify that positive-length token spans cover the decoded input contiguously through `input.Length()`. Check the opening banner as one block comment and `WString::Empty` as an identifier, `::` and an identifier. Inspect any unrecognized spans and record the observed token count. Nearly one million is a scale estimate. If a token dump helps, delete it from `<VlppRegex repo>/Test/Output` and remove its writer before committing.
2. Outside the timed traversal, feed `/*a\r\n\r\nb*/\n//c\nx::y` to one colorizer using the empty callback. Expect line lengths `3, 0, 3, 3, 4` and terminators CRLF, CRLF, LF and LF. The final range ends just after `y`. With the extended block-comment definition, check that `GetInternalState().delimiterSearch` is active after `/*a`, stays active across the empty line and clears after `b*/`.
3. After implementation, build and run the `UnitTest` project identified in `<VlppRegex repo>/Project.md` in both Debug x64 and Release x64. Use `<VlppRegex repo>/.github/Scripts/copilotBuild.ps1` and `<VlppRegex repo>/.github/Scripts/copilotExecute.ps1` with `-Mode UnitTest -Executable UnitTest` for the test run. Debug should pass its ordinary cases with zero benchmark executions. In the Release `<VlppRegex repo>/.github/Scripts/Execute.log`, verify the moved case prints its two original timings and each new case prints one info line of the form above with a numeric millisecond value. Check the passing test summary. Elapsed times are informational.

## REVIEW COMMENTS

at the end tell me the time cost of all performance test in x64

# UPDATES

## UPDATE

additionally Change the GacUI.cpp tokenizer and colonizer case to run 100 times, tell me the time cost, commit and push

# TEST [CONFIRMED]

Run the existing Release x64 suite and check which performance measurements appear. The requested output has two original Regex::TestHead readings and one reading each for whole-file token enumeration and line coloring. The Debug x64 run should execute only ordinary tests.

Compare the copied source bytes with the original. Verify that enumerated spans have positive lengths, cover the decoded fixture contiguously up to its end, recognize the opening block comment and split `WString::Empty` into three expected tokens. Inspect unrecognized spans and record the token count outside the timed traversal.

Check line ranges and terminators on the supplied five-line sample, including the empty line and final unterminated line. Verify the colorizer retains the pending block comment through the empty line and finishes it at the closer. Build and run both full x64 configurations. Record every Release timing from the final log and check Debug for a clean test summary and zero benchmarks.

Before the change, the full Release x64 run passed all 358 cases in 14 files. The only timing lines were the two original calls in `<VlppRegex repo>/Test/Source/TestRegex.cpp` at 1,901 ms and 1,744 ms.

For the continuation, check 703,318 tokens on each of 100 independent passes. Verify that the colorizer starts fresh for each of its 100 traversals of the prepared line ranges. Verify the pass count and aggregate timing in the Release x64 log, and calculate the mean time per pass from each total.

# PROPOSALS

- No.1 Benchmark both lexer traversals on the same C++ source [CONFIRMED]
- No.2 Run each GacUI.cpp traversal 100 times [CONFIRMED]

## No.1 Benchmark both lexer traversals on the same C++ source

Use one ordered C++ lexer and one fixed source file for both measurements. Compile the lexer and prepare each traversal before starting its timer. Count successful enumerator steps. For coloring, retain the input string, store each line body as a pointer and length, and pass its original terminator to the same colorizer.

### CODE CHANGE

`<VlppRegex repo>/Test/Source/TestPerformance.cpp` contains the original `FindRows` helper and both calls, along with two new cases. The `NDEBUG` guard covers the helpers and test registration. Both new cases read the fixture through the test resource path and assert that the read succeeded and produced a nonempty string. The project and filters register the new source. The repository generator updated the tracked Linux source inventory and makefile.

The token benchmark calls `Parse` with the default callbacks and creates the enumerator before timing. It asserts the verified fixture token count after the timer stops. The coloring benchmark prepares an `Array<Pair<const wchar_t*, vint>>`, creates the colorizer with an empty span callback, then times the calls to `Colorize` and `Pass`. Its five-line boundary check runs before the measured traversal. The one-time fixture inspection used a second enumerator in memory. Its instrumentation was removed after verification.

### CONFIRMED

The local fixture and `<GacUI repo>/Release/GacUI.cpp` were both 3,528,920 bytes with SHA-256 `cbc2982b9b9a0fe899beef61db88c4264756719601fdd15d79daf7a3cbb320a1`. The 703,318 positive-length tokens covered all 3,528,909 decoded UTF-16 code units in order, with zero gaps, overlaps or unrecognized spans. The opening banner was one block comment. The first `WString::Empty` produced the identifier `WString`, the operator `::` and the identifier `Empty`. The line index contained 85,256 physical lines.

The five sample line bodies started at offsets 0, 5, 7, 11 and 15, with lengths 3, 0, 3, 3 and 4. Their terminators were CRLF, CRLF, LF and LF. The last body ended immediately after `y` at offset 19. The delimiter search was active after `/*a` and the empty body, and cleared at `b*/`.

Debug x64 built with zero warnings and errors and passed 357 of 357 cases in all 14 files. The log contained zero benchmark executions and no CRT leak report. During development, an incremental Release binary stopped in the existing invalid-state test. CDB located the stop in exception handling. A clean Release rebuild passed that test. The final clean Release x64 build had zero warnings and errors and passed all 360 cases in 15 files.

The original single-pass Release x64 run recorded four intervals in `<VlppRegex repo>/.github/Scripts/Execute.log`.

| Measurement | Elapsed |
| --- | ---: |
| Regex::TestHead, 10,000,000 iterations over six strings, first call | 1,799 ms |
| Regex::TestHead, same inputs, second call | 1,728 ms |
| RegexTokens, all 703,318 tokens | 16 ms |
| RegexLexerColorizer, all 85,256 line bodies and their terminators | 16 ms |
| **Total measured time** | **3,559 ms** |

## No.2 Run each GacUI.cpp traversal 100 times

Use the existing C++ lexer, fixture and line ranges for all repetitions. Create a new enumerator or colorizer before timing each pass so that every traversal begins at the start of the file with fresh state. Sum the elapsed milliseconds across all 100 traversals.

### CODE CHANGE

In `<VlppRegex repo>/Test/Source/TestPerformance.cpp`, use one repetition count for both cases and include it in their test names. Time each inner traversal with the same clock as the original benchmark. Check the token count after each timed pass and print one total per case.

### CONFIRMED

The Release x64 tokenizer verified 703,318 tokens on each of 100 passes, for 70,331,800 tokens in total. The colorizer processed 85,256 line bodies and their terminators per pass, for 8,525,600 line bodies. Each timer covered traversal alone. The mean is the sum of the timed intervals divided by 100.

| GacUI.cpp benchmark | 100 passes | Mean per pass |
| --- | ---: | ---: |
| RegexTokens | 2,836 ms | 28.36 ms |
| RegexLexerColorizer | 2,642 ms | 26.42 ms |

The two GacUI.cpp measurements totaled 5,478 ms. The original Regex::TestHead case logged 1,745 ms and 1,797 ms. All four measured intervals totaled 9,020 ms.

Both x64 builds finished with zero warnings and errors. Debug passed 357 of 357 cases across 14 files with zero benchmark executions and no CRT leak report. Release passed all 360 cases across 15 files and logged one total for each of the 100-pass cases.
