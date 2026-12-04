# !!!INVESTIGATE!!!

# PROBLEM DESCRIPTION

`TODO_TASK.md` has completed, you need to finish the follow up tasks.

## Replacer parser error coverage

The first one is about verifying if `TestReplacerParser.cpp` covers all cases.
You are going to place break points to every `throw` statement in `ParseReplacerExpression` in `RegexReplacerExpression.cpp` only.
Run the unit test with debugger, when one break point is hit remove it.
After finishing the unit test you can check if any break point is leaving, it means uncovered stuff. Add test cases to `TestReplacerParser.cpp` if such.

### DETAILS

In `<VlppRegex repo>/Source/Regex/Replacer/RegexReplacerExpression.cpp`, `ParseReplacerExpression` delegates to the parser and the semantic checker. Three source lines throw on this path. `ReplacerExpressionParser<T>::SyntaxError` handles all syntax errors. Two overloads of `CheckReplacerExpressionAlgorithm<T>::Apply` reject an expansion body without its own anchor and an anchor outside a body.

### VERIFICATION

1. Run the Debug x64 unit test in CDB with `/F:TestReplacerParser.cpp`. Set a source breakpoint on each of the three throws. Record the input and call stack on the first hit through `ParseReplacerExpression`, then remove that breakpoint. The same test file calls the checker directly, so the stack matters for the two semantic errors.
2. Also break at each call to `SyntaxError` so the first syntax failure cannot mask an untested caller. The callers cover an expected delimiter, a missing index, an overflowing index, an invalid escape, an unescaped reserved character and an unexpected expansion delimiter. At the failure in `Expect`, record which of `<`, `$`, `>`, `)` and `}` was expected and keep that breakpoint until all five have been seen.
3. For each uncovered case, add the smallest input to `<VlppRegex repo>/Test/Source/TestReplacerParser.cpp`. Check the original input and its zero-based code-unit offset for syntax errors, or empty code and position `-1` for semantic errors. Repeat the filtered run after any additions. Record the hits and confirm that zero source sites remain uncovered.

## Nested list expansion

The second one is about adding more test cases to `TestReplacer.cpp`.
This is to verify nested list expansion expression.
One list expansion may has another list expansion inside, and the outer one may share some list anchors with the inner one.
Make test cases about this according to the specification written in `RegexReplacerExpression.h`.

### DETAILS

`<VlppRegex repo>/Test/Source/TestReplacer.cpp` already nests the same anonymous anchor in a body. The contract in `<VlppRegex repo>/Source/Regex/Replacer/RegexReplacerExpression.h` also covers partial overlap and nesting in a separator. Each expansion takes the shortest of its own anchor lists. Each inner evaluation starts at capture zero, and the outer body keeps its own iteration index.

### VERIFICATION

Use the existing `paired` and `named` patterns with `FormatCases` so both formatter overloads check the same expected text.

| Pattern and input | Replacer | Expected text |
| --- | --- | --- |
| `paired`, `a+b+c:d+e` | `{(<$*>)={(<$*>)(<$name;*>)$,}$/+}` | `a=ad,be+b=ad,be+c=ad,be` |
| `paired`, `a+b:c` | `{(<$*>)={(<$*>)(<$missing;*>)$,}$/+}` | `a=+b=` |
| `named`, `d+e+f` | `{(<$name;*>)$/[{(<$name;*>)$,}/]}` | `d[d,e,f]e[d,e,f]f` |
| `named`, `d` | `{(<$name;*>)$/[{(<$name;*>)$,}/]}` | `d` |

## Lexer tokens with a trailing delimiter

The third one is an enhancement to `RegexLexer_<T>`.
Currently it accepts a list of strings, a new constructor is added, meanwhile keeping the old one, but change its implementation so that they both call a shared initialization function.

The old constructor accepts a list of strings, its elements are regular expressions. Those regular expression should be pure so that each one could generates DFAs, and multiple DFAs will join and make a new DFA to speed up the tokenizer performance.

The new constructor extends the ability to tokenize something like C++'s raw string literal.
For example, if we want to recognize `R"abc(def)abc"`,
we define a token `R"[^(]*\(`,
and when a token is recognized, we parsed it using `R"(?[^(]*)\(`.
We take the match and format it using `\)(<$0>)"`, which prints `)abc"`.
And then we search the first occurance of `)abc"`. If it is found, the token ends there. If it is not found, the token is treated as failure.
Even when the original part of `R"abc(` is recognized, we now skip `R` as a failed recognization, this behavior is the same to the original version.

Now we want a new data strcutrure in the new constructor:
```C++
struct RegexTokenDefinition
{
    WString     tokenRegex;
    WString     trailingReplacer;
};
```
When `trailingReplacer` is empty, this token is pure. When `trailingReplacer` is not empty, the token goes the new feature above, we call it "extended token".

A pure token should be pure, pure here means `Expression::HasNoExtension` should return true.

An extended token should only be allowed to use limited extension, means `Expression::CanTreatAsPure` should return true, which only allows capturing.
In `Regex_<T>::Regex_` you can see that a false `HasNoExtension` but true `CanTreatAsPure` still construct a pure state machine.

I would suggest you holds a list of optional regex+replacer for extended tokens:
- Pure token gets empty.
- Extended token gets the data.
- It is a list of `Nullable<RegexExtendedToken>`.
```C++
struct RegexExtendedToken
{
    Regex<T>                        tokenRegex;
    Ptr<replacer::Expression<T>>    trailingReplacer;
};
```
When a token is recognized, it reads the token index and use the index to check this list, if it is not empty, follow the extended token route.

The new constructor accepts a list of `RegexTokenDefinition`, if all `trailingReplacer` is empty it works like the old constructor.
You are going to Update `TestLexer.cpp` and `TestColorizerExtended.cpp`, to use this new feature to parse:
- C++'s raw string literal, supports `R` and `LR`.
- C++'s multiline comment, although it could be implemented without the new feature, but you can use `///*` and `/*//` to create the token. This test case is for testing an extended token without actually using any capturing.
Add a few some other tokens, don't only recognize these two.
Follow existing test cases in these two files to keep them neat. Existing test cases should require no update because we don't delete the old constructor.

### DETAILS

- Follow the naming in `<VlppRegex repo>/Source/Regex/RegexLexer.h`. A `RegexTokenDefinition_<T>` with two `ObjectString<T>` fields gives the requested wide spelling through the `RegexTokenDefinition` alias. Have the string-list constructor supply empty replacers to the shared initializer. Preserve definition order. Validate the merged expression with `HasNoExtension()` for a pure entry and `CanTreatAsPure()` for an extended entry. A capture-free opener with a constant closer is a valid extended entry.
- Compile the capture regex and parse the replacer once per extended definition. The regex type in `<VlppRegex repo>/Source/Regex/RegexBase.h` is `Regex_<T>`, which deletes copy and move operations. Its optional record can hold a `Ptr<Regex_<T>>` and a `Ptr<vl::regex::regex_replacer::Expression<T>>`. In `<VlppRegex repo>/Source/Regex/Replacer/RegexReplacer.h`, `FormatRegexMatch` takes a replacer in the match's encoding. For a different input encoding, one option is to convert just the selected opener to the definition's encoding and the resulting delimiter back to the input's encoding.
- Use the same capturing opener for DFA selection and capture extraction. For the raw-string example, `L?R"(?[^(]*)/(` captures the tag for both prefixes and `/)(<$0>)"` formats the closer. The illustrative tag class accepts whitespace and tags of any length. Any C++ delimiter restrictions belong in the test's opener pattern. For a comment, `///*` matches the literal `/*` and the replacer `/*//` emits `*/`.
- The combined DFA selects the longest opener and breaks equal-length ties by definition order. The public `Walk` and `IsClosedToken` in `<VlppRegex repo>/Source/Regex/RegexLexerWalker.h` keep their DFA semantics. In `Parse` and `Colorize`, use the winning token ID to look up the extension. Openers `R"x(` and `R"y(` share an ID, but their captures produce different closers.
- Extract captures from a match that consumes the entire selected opener. A rich `MatchHead` can prefer a shorter alternative even on a buffer bounded to the opener. Search for the first literal delimiter starting immediately after the opener and include the whole delimiter in the token. A nonempty replacer that formats to an empty string closes at the end of the opener.
- In `<VlppRegex repo>/Source/Regex/RegexTokens.cpp`, start an extension only for an accepted DFA opener. A partial opener can already produce `completeToken == false` through the related-final-state path. On complete input, a missing closer makes the first Unicode scalar at the token start unrecognized (`token == -1`). Resume at the next scalar, including when a shorter ordinary token could match at the original start. The same fallback ensures progress if an extended match would consume zero code units. Adjacent unrecognized spans can coalesce.
- Finish built-in recognition before invoking `RegexProc_<T>::extendProc` for an extended token. This callback, declared in `<VlppRegex repo>/Source/Regex/RegexTokens.h`, receives the completed token as one span. Its `reading` pointer starts at the opener, `RegexProcessingToken::length` includes the closer, and `completeToken` is true on entry. The callback can update the ID and length. During incremental coloring, `colorizeProc` can already have reported fragments from earlier buffers.
- Update `Serialize` and the stream constructor together in `<VlppRegex repo>/Source/Regex/RegexLexer.cpp`. Alongside the DFA and state-to-token table, store the token IDs and source strings needed to rebuild the capture regex and replacer for each extended definition. The reader and writer may use a new layout for all lexers. Round-trip compatibility is required only for streams written in the new format. Downstream parser regeneration is a separate task.
- The requested `<VlppRegex repo>/Test/Source/TestColorizerExtended.cpp` will be a new test file. Use `<VlppRegex repo>/Test/Source/ColorizerCommon.h` and the callback examples in `<VlppRegex repo>/Test/Source/TestExtendProc.cpp` as references. Register the file in `<VlppRegex repo>/Test/UnitTest/UnitTest/UnitTest.vcxproj` and `<VlppRegex repo>/Test/UnitTest/UnitTest/UnitTest.vcxproj.filters`.

#### Proposed saved colorizer state

These types fit inside `RegexLexerColorizer_<T>` in `<VlppRegex repo>/Source/Regex/RegexLexerColorizer.h`. All lengths count input code units of type `T`.

```cpp
class TokenFragment : public Object
{
public:
    Ptr<const TokenFragment> previous;
    ObjectString<T>          text;
    vint                     totalLength = 0;
};

struct DelimiterSearch
{
    vint                     tokenId = -1;
    ObjectString<T>          delimiter;
    vint                     matchedPrefixLength = 0;
};

struct InternalState
{
    vint                      currentState = -1;
    vint                      interTokenId = -1;
    void*                     interTokenState = nullptr;
    T                         readingBuffer[6] = {};
    vint                      readingLength = 0;

    Ptr<const TokenFragment>  tokenText;
    vint                      lastFinalState = -1;
    vint                      lastFinalLength = 0;
    Nullable<DelimiterSearch> delimiterSearch;
};
```

- **While reading the opener**, `currentState` advances through the existing DFA. Retain the candidate text from its start and the most recent accepting state and length when the choice can cross a buffer boundary. If a longer match is still possible at the boundary, as with `a` in `(?a|ab)`, wait for more input. Once the DFA can go no further, use the last acceptance. For a winning extended definition, recover its captures from exactly `lastFinalLength` units and feed any lookahead past that point into the delimiter search. The existing related-token hint can color an undecided fragment.
- **While seeking the closer**, `delimiterSearch` holds the winning token ID and the formatted, nonempty delimiter. While it is present, the DFA is paused and `interTokenState` is null. An empty delimiter completes immediately. `matchedPrefixLength` counts the longest prefix of the delimiter that is also a suffix of the input read since the opener. On a mismatch, preserve any overlapping prefix. Color each pending fragment with `tokenId` and carry the search into the next call. If input stops, the search stays pending until more input arrives or the caller restores the start state. `Pass` feeds the same search when its UTF decoder completes a scalar, including CR and LF, without issuing a color callback.
- **Saving a snapshot** copies the DFA and search positions by value. `tokenText` points to the newest immutable fragment. Each node owns a counted copy of its input slice and records the cumulative length through that slice. Linking a new node shares earlier text with the snapshot and lets the caller reuse its input buffers. Once the opener is resolved, keep that history only if `extendProc` needs the complete token. An all-pure lexer uses the existing DFA path. The `void*` returned by `Colorize` and the caller's deleter refer exclusively to callback-owned `interTokenState`.
- **On completion**, clear the built-in search and opener checkpoint. If the token started in an earlier call and `extendProc` is installed, assemble the saved text and the available current input into one bounded buffer. Pass `start = 0`, the full token length through the closer, and `completeText = false`. The callback can consume more of the current input. Report the intersection of its resulting token span with the current buffer to `colorizeProc`, using buffer-relative offsets. Earlier fragments keep their reported colors. Release the colorizer's saved text and resume the DFA at the first unconsumed unit, or hand off to the existing caller continuation if the callback requests one.

### VERIFICATION

1. Compare both constructors on pure definitions, including a longest match and an equal-length tie. Reject a capture with an empty replacer, a rich-only opener such as a lookahead with a nonempty replacer, and a malformed replacer at construction. Mix raw strings and comments with identifiers, numbers and punctuation in the positive tests.
2. In `<VlppRegex repo>/Test/Source/TestLexer.cpp`, check enumeration and `ReadToEnd` for `R"()"`, `LR"a+(x)a")a+"7`, and a multiline body. In the `LR` example the raw token includes `)a+"` and `7` starts the next token. Two adjacent raw strings with the same tag must yield two tokens. Check token IDs, text, code-unit spans, row and column endpoints, and `completeToken`. For comments, `/**/` consumes four characters and `/*/` lacks a closer after the opener.
3. Give the lexer ordinary tokens for `R` and for the quote. On `R"x(body` with no closer, expect an error spanning just `R`, then the quote token and normal tokenization of the remaining input. In a separate fixture with opener `(?a|ab)`, replacer `(<$0>)` and punctuation token `!`, input `ab:ab!` must produce `ab:ab` followed by `!`. Replacing the closer expression with `(<$missing>)` makes the first token just `ab`.
4. Walk `R"x(` and `R"y(` from the start state and check that both reach a final state with the same token ID. Parse `R"x(a)x"R"y(b)x")y"` and check for two raw-string tokens. The second token includes the embedded `)x"` and ends at `)y"`.
5. Supply only `colorizeProc` and colorize a raw string and a comment, each followed by an ordinary token. Include a token spanning a newline within one exact-length buffer. Also split `/*text*/7` immediately before the closing slash. In the second buffer expect one unit of comment followed by one unit of number. Check IDs and buffer-relative spans using one definition encoding with `wchar_t`, `char8_t`, `char16_t` and `char32_t` inputs containing a supplementary character.
6. Install `extendProc` for both `Parse` and single-buffer `Colorize`. On `R"x(a)x"!7`, assert one call for the raw string with its token ID, `completeToken == true`, and the eight code units `R"x(a)x"` at the start of `reading`. Have the callback change the ID and consume the following `!`. The reported token must use that ID and cover nine units, with `7` starting at offset nine. When `Parse` receives the missing-closer input in step 3, expect zero calls for the raw-string ID.
7. Round-trip pure definitions and a mixed definition list through a fresh `MemoryStream` using the revised writer and reader. Compare token IDs and extents before and after loading for an ordinary token, two raw strings with different tags, and a comment with a constant closer.
8. After implementation, build Debug x64 and run the unit tests from `<VlppRegex repo>/Project.md`. Check that the parser, formatter, lexer, colorizer and existing callback suites all ran and inspect the Debug leak report.

#### Split-buffer cases

- Supply `R"ta`, `g(body)ta`, and `g"!7` in separate calls. After the second buffer the delimiter is `)tag"` and three units (`)ta`) have matched. Save the state with `GetInternalState`, reuse the first two input buffers, and make an empty call. The final buffer triggers the first `extendProc` call for the raw string. It receives `R"tag(body)tag"` with length 15. Have it change the ID and consume a following `!` when present. The final buffer gets the new ID at offset 0 for length 3 and the number at offset 3 for length 1. Earlier buffers retain the colors already reported.
- Restore that saved state with `SetInternalState` and instead supply `X)tag"7`. The callback must see `R"tag(body)taX)tag"`. Restore it again and repeat the original ending to verify that either continuation leaves the snapshot usable. Also split the `ab:ab!` example in step 3 just after `a` and verify that the longer opener wins.
- Save a comment state after `/*a*`. Continuing with `*/7` must close at the slash, exercising the overlapping stars. Restore it, pass CR and LF through `Pass`, then colorize `/b*/7`. The first slash is comment text and the later `*/` closes it. Include the passed CR and LF in the text seen by `extendProc`. From the same snapshot, closing with `Pass('/')` must complete the extension without emitting a color span for the passed slash.
- Stop after `R"x(body`, restore the initial state, and colorize `7` as the start of a new document. Expect a number token and zero raw-string calls to `extendProc`.

## REVIEW COMMENTS

### End of input during incremental coloring

**review comment**: `Colorize` in `<VlppRegex repo>/Source/Regex/RegexLexerColorizer.h` takes a bounded buffer and emits its colors immediately. A line ending in `R"x(` looks identical whether the next line closes the token or the document ends there. The API has no end-of-document signal or way to revise a previous callback.

**suggested solution**: Apply the one-scalar failure rule in whole-input `Parse`. For incremental coloring, color the token provisionally through each buffer and keep it open until the delimiter arrives or the caller restores the start state. Save the captured delimiter and any partial match in the colorizer state so restoring a snapshot reproduces the same result.

The same below, recognizing `R"x(` would trigger the "extended" part to recognize the whole token, before doing colorization.

**review comment**: If one call supplies `R"x(a` and the next supplies `)x"7`, the eight-unit raw string completes in the second call. The first call's color buffer may already have been reused. In `<VlppRegex repo>/Test/Source/ColorizerCommon.h`, the callback writes offsets into the current buffer, which has only four units in the second call. Copying the token text would let `extendProc` inspect it, but would still leave no way to address the first buffer's colors. If input stops after the first call, there is also no signal that this was the final buffer.

**suggested solution**: For line-at-a-time coloring, give the colorizer access to the complete source and the range being colored. It can recognize the token, run the user callback once, then report the intersection of the final span with each requested range. A smaller contract would make each supplied buffer the search limit for built-in extensions, applying the missing-closer rule at its end and requiring a multiline token to be supplied in one call. These choices give different results for the two calls above.

Agreed in the follow-up review. Carry the built-in delimiter search in the saved colorizer state, color the available fragment on each call, and deliver the whole token to `extendProc` when the closer arrives. Applying a later ID change to a previously colored buffer would require the caller to repaint it. [Proposed saved colorizer state](#proposed-saved-colorizer-state)

### Caller extension callbacks on extended tokens

**review comment**: `RegexProc_<T>::extendProc` in `<VlppRegex repo>/Source/Regex/RegexTokens.h` can change the token ID and length and supply a caller-owned continuation. The trailing delimiter can also span buffers. When both extensions apply to the same opener, the task leaves the callback order and ownership of the pending token open.

**suggested solution**: Let the built-in extension handle extended tokens through their closer. Call `extendProc` for ordinary token IDs and `colorizeProc` for both kinds. Store the pending delimiter in the colorizer's saved state and reserve the returned pointer and the caller's deleter for state created by the callback. Verify both kinds in one lexer with a user callback installed.

User callback will be called after an extended token is completely recognized. That is the callback will see a complete raw string literal for example. It will not be given which part is the original regex and which part is the replacer.

### Scope of the public DFA walker

**review comment**: `Walk` and `IsClosedToken` in `<VlppRegex repo>/Source/Regex/RegexLexerWalker.h` expose the combined DFA. The state number after `R"x(` can be identical to the one after `R"y(`, although the two tokens require different closers. A caller interpreting the opener as a complete raw string would get the wrong boundary.

**suggested solution**: Document direct walker results as opener recognition for extended definitions. Put delimiter recognition in `Parse` and `Colorize`. Verify that the walker reports the opener while the other two entry points include the closer.

This is expected. Since they are all raw string literal, they are going to share the same token id. And a replacer is binded to that token id, the "extended" part will be triggered only after a token is recognized from the DFA.
You don't need to touch the DFA token recognizing part, the idea is that, in the automaton we treat `R"x(` the token, and once we read this token, we trigger extra "extended" part to make it longer.

### Serialization of extended definitions

**review comment**: `Serialize` and the stream constructor in `<VlppRegex repo>/Source/Regex/RegexLexer.cpp` write and read only the DFA and state-to-token table. Round-tripping the proposed definition that way would silently turn a raw string into an opener-only token. Existing generated parsers embed pure lexer streams using `<VlppParser2 repo>/Source/Lexer/LexerCppGen.cpp`.

**suggested solution**: Keep the existing stream representation for all-pure lexers. For extended lexers, use a distinguishable format that records the definition index, capturing opener and replacer text needed to rebuild each extension. Verify a legacy pure stream and an extended round trip with a tagged raw string and a comment.

This would be an expected breaking change, no worry about `VlppParser2` and other downstream repos. Although it is non-scope here, they will need to take refresh `VlppParser2` implementation and regenerated affected code with the new `GlrParserGen`.
For this task only fix the current repo, I would expect `Build.ps1` is going to handle the rest but you don't need to call it right away.
No backward compatibility is required for the serialization.

# UPDATES

# TEST [CONFIRMED]

Run the Debug x64 parser suite in CDB. For each throw reachable from ParseReplacerExpression, inspect a stack and its input. Check all six syntax failure callers and all five expected delimiters. Add a case only for a missing error path.

Exercise both formatter overloads with the four specified nested expansions. Verify the lexer with whole-input tokens, callback spans, saved incremental state, mixed input encodings and serialization. Run the project tests and inspect the Debug leak output after source changes.

# PROPOSALS

- No.1 Measure parser error coverage in the filtered test run [CONFIRMED]
- No.2 Exercise nested expansions with shared anchors [CONFIRMED]
- No.3 Resolve trailing delimiters after the DFA selects an opener [CONFIRMED]

## No.1 Measure parser error coverage in the filtered test run

Use source breakpoints on the three throws and six syntax-error call sites in `<VlppRegex repo>/Source/Regex/Replacer/RegexReplacerExpression.cpp`. Retain the expected-delimiter breakpoint until each delimiter has failed. Inspect the parser frame to distinguish parsed input from a direct call to the semantic checker.

### CODE CHANGE

Use the existing syntax and semantic error assertions in `<VlppRegex repo>/Test/Source/TestReplacerParser.cpp` to verify the recorded inputs and offsets.

### CONFIRMED

CDB ran the Debug x64 executable with `/F:TestReplacerParser.cpp`. All 63 cases passed. Each of the three throws and six syntax callers fired for all four character types, covering 36 source addresses. The final `bl` listing was empty. The existing assertions already cover every requested site.

The first wide-character hits in `<VlppRegex repo>/Source/Regex/Replacer/RegexReplacerExpression.cpp` had the following inputs and stacks, listed from the test helper toward the throw.

| Throw line | Input | Stack |
| --- | --- | --- |
| 27 | `/d` | `AssertSyntaxError → ParseReplacerExpression → Parse → ParseSequence → ParseLiteral → SyntaxError` |
| 239 | `{}` | `AssertParseSemanticError → ParseReplacerExpression → CheckReplacerExpression → Invoke → ListExpansionExpression::Apply → Visitor::Visit → CheckReplacerExpressionAlgorithm::Apply` |
| 248 | `(<$*>)` | `AssertParseSemanticError → ParseReplacerExpression → CheckReplacerExpression → Invoke → ListAnchorExpression::Apply → Visitor::Visit → CheckReplacerExpressionAlgorithm::Apply` |

The tests verified empty exception code and position `-1` for both semantic failures. For syntax failures they checked the original input and its zero-based code-unit offset.

| Caller line | Error | First input | Offset |
| --- | --- | --- | --- |
| 41 | Expected `<` | `(` | 1 |
| 41 | Expected `$` | `(<` | 2 |
| 41 | Expected `>` | `(<$9x>)` | 4 |
| 41 | Expected `)` | `(<$0>` | 5 |
| 41 | Expected `}` | `{(<$*>)` | 7 |
| 59 | Missing index | `(<$>)` | 3 |
| 67 | Overflowing index | `(<$92233720368547758070>)` | 22 |
| 134 | Invalid escape | `/d` | 1 |
| 146 | Unescaped reserved character | `)` | 0 |
| 214 | Unexpected expansion delimiter | `$` | 0 |

## No.2 Exercise nested expansions with shared anchors

Use different inner and outer list lengths to expose a shared iteration index. A missing inner list must leave each outer iteration intact. An expansion in the separator must restart on each use and run only between iterations.

### CODE CHANGE

Add four rows to the repeated and nested anchor cases in `<VlppRegex repo>/Test/Source/TestReplacer.cpp`. The existing `FormatCases` helper checks the string and buffer overloads, the measured length and the buffer boundary.

### CONFIRMED

Both overloads produced `a=ad,be+b=ad,be+c=ad,be`, `a=+b=`, `d[d,e,f]e[d,e,f]f` and `d`. The shorter inner capture list governed only the inner body, and nested separators restarted at the first capture. Debug x64 built with zero warnings and errors. All 329 tests in 12 files passed, and the Debug log ended at the passing totals with no leak dump.

## No.3 Resolve trailing delimiters after the DFA selects an opener

Both constructors feed the same DFA builder. Compile each extended definition's capture expression with an end assertion and parse its replacer once. This forces the captures to cover the DFA-selected opener, including alternatives with different lengths. Serialize the source of each extension alongside the DFA.

### CODE CHANGE

Share the literal delimiter search between whole-input parsing and incremental coloring. Whole-input failure advances by one scalar. In a colorizer, checkpoint the latest accepted opener, retain input fragments across calls and save the matching delimiter prefix by value. Dispatch the user callback when the delimiter completes and project the resulting span onto the current buffer. Keep the walker and the all-pure colorizer on their existing DFA paths.

Check that an ordinary final state with no route to an extended opener still dispatches its callback at the buffer boundary. Record that reachability when building the DFA and preserve it in the stream. If an opener accepts zero units, resolve its definition index from the accepting component DFA. Exercise a caller-owned continuation, historical lookahead, UTF-8 captures and scalar fallback.

Group saved slices into immutable trees of equal height as they arrive. A caller can pass a long body one code unit at a time. Grouping bounds the stack depth when releasing that history and shares the original slices with snapshots.

### CONFIRMED

Before implementation, compiling the longest-opener case against the original public API failed on the missing `RegexTokenDefinition` and constructor. With the new API, `ab:ab!` produced `ab:ab` and `!`. Both parse entry points agreed on raw strings, adjacent equal tags, different tags, comments, row and column endpoints, partial openers and missing delimiters. A UTF-32 opener generated a supplementary UTF-8 delimiter, and failure advanced by its four-unit scalar.

The built-in search delivered each completed extended token to the callback once. The callback received the full token text after buffer reuse and snapshot restoration, could consume a following exclamation mark and could hand off to a caller-owned continuation. The split comment tests checked overlapping stars and passed line endings. The long comment test reconstructed the same 16,384 passed body units from a saved snapshot twice.

The pure and mixed stream round trips preserved token IDs and extents. The mixed stream also loaded under a different definition encoding. An ordinary token callback ran at the end of a buffer when an extended opener was unreachable.

The Windows Debug x64 build had zero warnings and errors. All 349 cases in 13 files passed, including the parser, formatter, lexer, walker, both colorizer suites and the existing callback suite. The Debug log ended at the case total with no CRT leak dump. The repository generator added the new test source and object rule to the Linux inventory.
