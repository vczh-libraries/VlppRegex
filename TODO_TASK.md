I would like you to split `Regex.h` and `Regex.cpp` to:
- `Regex.h`:
  - include all below header files.
- `RegexBase.(h|cpp)`: from `RegexString_` to `Regex_`
- `RegexTokens.(h|cpp)`: and then all the way to `RegexTokens_`
- `RegexLexerWalker.(h|cpp)`: and then all the way to `RegexLexerWalker_`
- `RegexLexerColorizer.(h|cpp)`: and then all the way to `RegexLexerColorizer_`
- `RegexLexer.(h|cpp)`: and then all the way to `RegexLexer_`

The above range describes what should be included in the headers. You still need to move additional contents:
- Header file:
  - template instantiation from `Regex.h`
- Cpp file:
  - template instantiation from `Regex.cpp`
  - necessary types that do not appear in `Regex.h`

If the original content is in a header file, it will be still moved to a header file.
If the original content is in a cpp file, it will be still moved to a cpp file.
New header/cpp files should include enough `#indlude` and forward declarations, do not include unnecessary forward declarations, all forward declarations should be on top.

In original files there are comments like
```c++
/***********************************************************************
BLAHBLAHBLAH
***********************************************************************/
```
for grouping, they should be brought to new files.

`Regex.h` will still be the entry.

To verify:

Make sure the unit test in this repo pass.

Release `VlppRegex` to all downstream repos:
- VlppReflection
- VlppParser
- VlppParser2
- Workflow
- GacUI
Make sure they compile but no need to run any test.
