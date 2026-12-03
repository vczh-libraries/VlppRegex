RegexReplacerExpression.h and RegexReplacer.h includes incomplete content but already has self-contained information.
You are going to complete the rest, as well as RegexReplacerExpression.cpp and RegexReplacer.cpp.
A general rule to follow is that:
- You are going to study how a parser is done in RegexParser.cpp, which is compact, efficient in both time and space, consume characters one by one each time in a structure of top-down recursive parser.
  - You don't have to worry about surrogate pairs when involving char16_t.
- Although everything is template but you are going to follow other files for template instantiations, so that users are only allowed to use wchar_t/char8_t/char16_t/char32_t.
  - wchar_t is equivalent to char16_t or char32_t in different platforms, handle it like other instantiations.
- The comment in ParseReplacerExpression defines everything:
  - You are going to verify the comment and only make fix when there are typos and wrong information.
  - This is required to be done during review phase, which is a special requirement.
- Just like RegexExpression.h, you are going to follow it and create a visitor and altorithm pattern.
  - Any recursive work on the expression is required to use them.

To verify:
- You are going to create test cases in TestReplacerParser.cpp and TestReplacer.cpp.
- The parser test should complete and cover all possible cases of incorrectness:
  - All parse or check errors are required to raise RegexReplacerException.
  - You can put break points in all throw expressions here, whenever it is hit you release it, after the unit test is finished, if there are remaining break points, it means the unit test does not cover all of them.
- The format test should cover all possible corner cases.
- When creating test cases, study how Test(Parser|Pure|Rich).cpp is written:
  - You are additionally required to organize them neat, so that it is easy to read by human, make less noise there.
  - When you are able to list input/output together very clearly, it will be easy to judge by human if the test case itself is correct or not.
  - When organizing format tests, I would suggest each pair of regex and replacer runs again multiple string for matching, organizing test cases in this way improves readability.

## DETAILS

- Read names with the identifier rule from `<VlppRegex repo>/Source/Regex/AST/RegexParser.cpp` (`[A-Za-z_][A-Za-z0-9_]*`). Read indices as nonnegative decimal values that fit in a `vint`. In a replacer, `(<$0>)` selects the first anonymous capture and `(<$name>)` selects capture zero in that group.
- Use the literal escapes supported by `ParseCharSet` outside character sets in `<VlppRegex repo>/Source/Regex/AST/RegexParser.cpp`. Both prefixes accept `r`, `n`, `t` and escaped punctuation from that table. Reject character-class escapes, the wildcard escape `/.`, unknown escapes and a trailing prefix. Outside capture references, an unescaped `$` introduces one separator per expansion. Escape literal parentheses, angle brackets, braces, question marks and dollar signs.
- Scan literal spans in `T` code units and combine adjacent ordinary and escaped text in one literal node. An empty literal represents an empty replacement. An explicitly empty separator joins the same way as an omitted separator. Reject an empty body because every expansion needs an anchor.
- Give each of the five replacer nodes in `<VlppRegex repo>/Source/Regex/Replacer/RegexReplacerExpression.h` one dispatch method that passes its pointer to `Visit`. On each check, record each distinct name from the body's own anchors once in `_anchorNames`. Repeated occurrences read the same capture in each iteration. A fixed-index reference does not supply an anchor. The formatter takes the parsed expression handle, uses the same visitor interface as the checker and keeps iteration indices local to each expansion.
- Pass the regex that produced the match to both formatter overloads. Resolve named captures and anchors through `regex.CaptureNames()` in the pattern's encoding, then use the resulting ID in `match.Groups()`. An unknown name or a group that did not participate supplies an empty list.
- Implement the string-returning `FormatRegexMatch` in terms of the buffer overload declared in `<VlppRegex repo>/Source/Regex/Replacer/RegexReplacer.h`. Its size includes the terminal zero, so even an empty result needs one element.

  ```cpp
  auto bufferSize = FormatRegexMatch<T>(regex, match, expression, nullptr);
  Array<T> buffer(bufferSize);
  buffer[bufferSize - 1] = 0;
  FormatRegexMatch<T>(regex, match, expression, &buffer[0]);
  return ObjectString<T>(&buffer[0]);
  ```

- Follow the header declarations and corresponding explicit instantiations in `<VlppRegex repo>/Source/Regex/RegexBase.h` and `<VlppRegex repo>/Source/Regex/RegexBase.cpp` for all four character types. Both formatter overloads support all 16 combinations of pattern and match character types. Register the two implementation files and the two test files in `<VlppRegex repo>/Test/UnitTest/UnitTest/UnitTest.vcxproj` and its matching filters file.

## VERIFICATION

1. In `<VlppRegex repo>/Test/Source/TestReplacerParser.cpp`, check the AST for an empty replacement, each capture spelling, adjacent literals and references, both escape prefixes, and expansions with omitted, empty and nonempty separators. Inspect each expansion's own anchor names, including those of an expansion inside a separator. Rename an anchor and check the tree again to catch stale metadata.
2. Check that `/n` emits LF and `/$` emits a dollar sign. Exercise both escape prefixes with literal punctuation. Give each syntax error its own input, including `/d`, `/.`, an unknown or unfinished escape, a bare dollar or parenthesis, a second separator, a malformed name or index, integer overflow and missing closing delimiters. Check that `RegexReplacerException<T>` carries the original code and zero-based offset in `T` code units, including end of input and an error after a supplementary character.
   For semantic errors, cover a top-level anchor, a direct anchor in a separator and a body whose only anchor belongs to a nested expansion. Assert empty code and position `-1` both when parsing invokes the checker and when checking an invalid hand-built tree directly. Use the requested throw-site breakpoints to find gaps.
3. In `<VlppRegex repo>/Test/Source/TestReplacer.cpp`, use real matches and group input/output rows by regex and replacer. Run the three examples in the header. For the paired-list example, also check `a:d+e` and `a+b:d` both produce `[a-d]`. Cover zero iterations, fixed anonymous and named references, a missing group, an optional group that did not participate, and an index just past the last capture.
4. With anonymous captures `a,b`, `{(<$*>)-(<$*>)$,}` produces `a-a,b-b`. Check the same behavior for repeated named anchors and verify each expansion records the name once. With anonymous captures `a,b,c` and captures `d,e` in `name`, nesting in the body with `{(<$*>){(<$name;*>)$/+}$,}` produces `ad+e,bd+e,cd+e`. Nesting in the separator with `{(<$*>)${(<$name;*>)$/+}}` produces `ad+ebd+ec`. Reuse `(<$x>)` with `(<x>a)` and `(<y>a)`, passing each regex with its own match. The expected outputs are `a` and the empty string, even though each regex has a single numeric group.
5. Compare both formatter overloads on empty output, a supplementary character and a nested expansion. Set the last buffer element to zero before the fill call. Check that both calls return the expected text length in `T` code units plus one, that the buffer contains the expected text and terminator, and that the returned string contains the same text. An empty result must measure one unit and return an empty string.
6. Link and call parse and check for all four character types, and both formatter overloads for each pattern and match character-type pairing. Use a named capture in a mixed-encoding case to exercise name lookup. Build Debug x64 and run the unit tests as specified in `<VlppRegex repo>/Project.md`. Confirm both new test files ran and check the Debug leak report.

## REVIEW COMMENTS

### Repeated anchors in one body [CLOSED]

**review comment**: The original grammar both required unique anchors and allowed multiple anchors with the same name. For `{(<$*>)-(<$*>)$,}` on anonymous captures `a,b`, those rules give either a check error or `a-a,b-b`.

**suggested solution**: Allow repeated occurrences to read the same capture in each iteration. Record each distinct name once in that expansion's `_anchorNames`, including the empty name for anonymous captures.

`a-a,b-b` is the correct result, anchors with the same name is allowed in the same list expansion expression.

### Escapes and literal punctuation [CLOSED]

**review comment**: The regex parser gives `/n` a literal value and `/d` a character-class meaning. The replacer only emits text. Its grammar also leaves plain parentheses, a top-level `$` and a second separator `$` unspecified, which affects which inputs the parser should reject.

**suggested solution**: Follow `UnescapeTextForRegex` in `<VlppRegex repo>/Source/Regex/AST/RegexParser.cpp` for complete escapes. Decode `r`, `n` and `t`, copy any other escaped character literally, and reject a trailing escape prefix. Recognize `(<$` as the capture opener. Treat ordinary parentheses and a top-level `$` as text, and reject an unmatched `}` or a second separator in the same expansion.

Escaping is going to follow exactly like regex expression, `/n` will be a valid escaping for LF since it is technically a literal, but things like `/d` should be explicitly rejected instead of treating it like the `d` character. So that to keep escaping align with each other.
`$` will be only allowed to specify the separator, which makes `/$` the actual `$` character, matching with regex expression syntax.
Characters like `()<>{}` is only allowed for replacer syntax, escaping is required when users want to say the actual `()>?{}` characters, matching with regex expression syntax.

### Source locations for semantic errors [CLOSED]

**review comment**: `CheckReplacerExpression` receives only the AST. The nodes carry neither source text nor offsets, yet `RegexReplacerException<T>` exposes both. Direct callers can also supply a hand-built tree.

**suggested solution**: During parsing, retain the original text and opening offsets needed to report an offending anchor or anchorless expansion. For a direct check on a node constructed without source information, throw the same exception with empty code and position `-1`.

Just pass empty and -1 to `RegexReplacerException`, it is fine.
