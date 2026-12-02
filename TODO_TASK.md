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
New header/cpp files should include enough `#include` and forward declarations, do not include unnecessary forward declarations, all forward declarations should be on top.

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

## DETAILS

- Give each new header its own include guard. Keep the nine `wchar_t` aliases and the `extern template` declarations with the types that own them. This includes the matching member templates of `RegexBase_` and the `Parse`, `Walk` and `Colorize` member templates of `RegexLexerBase_`. The latter also owns the non-template `Walk()` overload.
- The token header owns `RegexProcessingToken`, the three callback types and `RegexProc_<T>`. The colorizer stores both `RegexProc_<T>` and `RegexLexerWalker_<T>` by value, so its header includes the token and walker headers. Forward-declare the colorizer template in the walker header for friendship. The token, walker and colorizer classes also grant `RegexLexerBase_` access to their protected constructors.
- Keep `RegexTokenEnumerator<T>` and `DefaultDiscard` in `<VlppRegex repo>/Source/Regex/RegexTokens.cpp`. Forward-declare `vl::stream::IStream` in the lexer header. Move the declarations of `ReadInt`, `ReadInts`, `WriteInt` and `WriteInts` to `<VlppRegex repo>/Source/Regex/RegexLexer.cpp` for lexer serialization. Their definitions live in `<VlppRegex repo>/Source/Regex/RegexPure.cpp`.
- Both pattern constructors use `U32<T>::ToU32`, and `Regex_<T>` also uses `FromU32` for capture names. Keep the four `U32<T>` specializations in `<VlppRegex repo>/Source/Regex/RegexBase.cpp`. The lexer constructor can pass a `char32_t` pattern straight to the parser and use `vl::ConvertUtfString<T, char32_t>` for the other three character types. This gives CodePack a single definition of each specialization.
- Replace the old implementation entry with the five new ones in `<VlppRegex repo>/Test/UnitTest/UnitTest/UnitTest.vcxproj`. Register the five headers there and mirror all entries in the `Regex` filter in `<VlppRegex repo>/Test/UnitTest/UnitTest/UnitTest.vcxproj.filters`. Remove `<VlppRegex repo>/Source/Regex/Regex.cpp` once its contents have moved. Regenerate the tracked Linux source list and makefile from the updated project using `<VlppRegex repo>/.github/Ubuntu/build.sh` from `<VlppRegex repo>/Test/Linux`.

## VERIFICATION

1. Compare the split headers and implementations against the original 68 public explicit instantiation signatures. Each needs one `extern template` declaration and one matching definition. Check all nine aliases and all four character types (`wchar_t`, `char8_t`, `char16_t`, `char32_t`). Compile each implementation with its own header first so the build also checks that each header stands on its own.
2. Build Debug x64 from `<VlppRegex repo>/Test/UnitTest` with `<VlppRegex repo>/.github/Scripts/copilotBuild.ps1`. Run `<VlppRegex repo>/.github/Scripts/copilotExecute.ps1` with `-Mode UnitTest -Executable UnitTest` for the full suite. Check the file and case totals and the Debug leak report. The existing suite exercises the umbrella header, Unicode matching and tokenization, walker and colorizer state, callbacks and lexer serialization.
3. Run `<Tools repo>/Tools/CodePack.exe` with `<VlppRegex repo>/Release/CodegenConfig.xml`. Check that the generated wrappers in `<VlppRegex repo>/Release/IncludeOnly` reference the five new pairs and that every include resolves. Copy `<VlppRegex repo>/Release/VlppRegex.h` and `<VlppRegex repo>/Release/VlppRegex.cpp` into each downstream `<consumer repo>/Import` and compare both file hashes with the release.
4. Build and link Debug x64 for `<consumer repo>/Test/UnitTest/UnitTest.sln` in VlppReflection, VlppParser, VlppParser2 and Workflow, and for `<GacUI repo>/Test/GacUISrc/GacUISrc.sln`. For VlppParser, invoke `<VlppRegex repo>/.github/Scripts/copilotBuild.ps1` from the VlppParser solution directory. The wrapper selects the solution from its working directory. Record the build result for each of the five consumers.

## REVIEW COMMENTS
