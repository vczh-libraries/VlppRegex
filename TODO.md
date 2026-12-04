# TODO

## RegexReplacer + RegexTokenizer upgrade

- `TestReplacer.cpp` adds list expansion test cases without separator.
- Review `Recognize lexer tokens with capture-derived trailing delimiters` for extended tokens around tokenizer and colorizer.
  - Make `RegexTokens` use `RegexLexerWalker`.
  - Complete new performance test.

## 2.0

- Ensure there is no way to say a specific character in regex which does not fall in UTF-16 range (0 - 10FFFF).
- Optimize `PureInterpretor::CharMap`, only 0 - 127 is in an array, others are in a range map.
