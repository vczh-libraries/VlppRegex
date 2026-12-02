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
