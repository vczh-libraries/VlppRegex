# !!!INVESTIGATE!!!

# PROBLEM DESCRIPTION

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

# UPDATES

# TEST [CONFIRMED]

The original source pair provides the reference for the public API. Compare the full explicit instantiation signatures and wide-character aliases with the split files, count each occurrence, and check which component owns it. Compile each implementation with its own header first. Check both Visual Studio inventories and the generated Linux build files.

The existing suite in `<VlppRegex repo>/Test/Source` exercises matching, captures, token enumeration, callbacks, walker and colorizer state, and stream serialization. Build and run the full Debug x64 suite before and after the split. All files and cases must pass and the Debug log must finish without a leak dump.

Generate the release with CodePack, resolve every include from the IncludeOnly wrappers, and compare the two published files with all five imports by SHA-256. Build and link the requested Debug x64 solution in each consumer.

At revision `a293879`, the umbrella header declares all 68 explicit instantiations and all nine wide-character aliases. The corresponding 68 definitions live in one implementation file. Each character type has 17 signatures. The original Debug x64 build completed with zero warnings and errors. All 227 cases in 10 files passed and the log ended at the case total.

# PROPOSALS

- No.1 Split matching, tokens, walker, colorizer and lexer by ownership [CONFIRMED]

## No.1 Split matching, tokens, walker, colorizer and lexer by ownership

Move the existing grouped declarations, method definitions and explicit instantiations together by component. The walker needs a forward declaration for its colorizer friend. The colorizer needs full definitions of its walker and callback bundle. The lexer needs complete return types for its factory methods. Keeping the UTF-32 conversion specializations in the matching implementation gives CodePack one definition of each.

### CODE CHANGE

- Keep `<VlppRegex repo>/Source/Regex/Regex.h` as the public entry point. Give each component a guarded header and a translation unit that includes that header first. Preserve the existing grouping comments, inline methods, aliases and explicit instantiations.
- Place the token enumerator and default discard predicate with tokenization. Place stream helper declarations with serialization. Pass UTF-32 lexer patterns directly to the parser and convert the other character types with `vl::ConvertUtfString`.
- Register the five pairs in the Visual Studio project and its Regex filter, generate the Linux inventories, regenerate the release and copy it into all five consumers.
- Update the pattern-matching knowledge base's source reference to `<VlppRegex repo>/Source/Regex/RegexBase.cpp`, where the constructor selects the matching engine.

### CONFIRMED

All 68 explicit instantiation signatures from revision `a293879` occur exactly once in a split header and once in its corresponding implementation. Each of the four character types accounts for 17 signatures. The nine aliases still resolve to the same wide-character types.

| Component | Paired instantiations | Wide-character aliases |
| --- | ---: | ---: |
| RegexBase | 40 | 3 |
| RegexTokens | 4 | 3 |
| RegexLexerWalker | 4 | 1 |
| RegexLexerColorizer | 4 | 1 |
| RegexLexer | 16 | 1 |

Compared all five groups of declarations and method bodies with the original, including their documentation, inline methods and grouping comments. The lexer pattern constructor passes UTF-32 directly to the parser and uses the shared conversion routine for the other encodings. The remaining grouped contents matched after ignoring trailing whitespace. Each implementation compiled with its own header first. The Visual Studio project and its Regex filter both list the umbrella header and all five pairs.

The VlppRegex Debug x64 build completed with zero warnings and errors. The full suite passed 10/10 files and 227/227 cases. The Debug execution log ended at the case total with no memory leak dump.

The repository's Ubuntu build script regenerated `<VlppRegex repo>/Test/Linux/vmake.txt` and `<VlppRegex repo>/Test/Linux/makefile` under Git Bash. Comparing both files to the previous revision showed that the single implementation and its object rule were replaced by the five component implementations and their rules. Generation completed before the native compile step stopped because GNU Make was unavailable on this Windows host.

CodePack regenerated the release and both IncludeOnly wrappers. All 15 header includes and 17 implementation includes resolved using the source tree and import directory. The wrappers reference every new pair. The amalgamated implementation contains one definition for each of the four UTF-32 conversion specializations.

The SHA-256 values of the release files matched the corresponding imports in each of the five repositories.

| Release file | SHA-256 |
| --- | --- |
| `<VlppRegex repo>/Release/VlppRegex.h` | `C8E476FB1857D19A0CFB51A1E44291961DA1795D569F355CE8EDDA88F93575C9` |
| `<VlppRegex repo>/Release/VlppRegex.cpp` | `8139811A2ECBED99EC9A255D14A473A026F406A0C379AEDD4D5AD62AB2CDB786` |

| Debug x64 solution | Build and link | Warnings | Errors |
| --- | --- | ---: | ---: |
| `<VlppReflection repo>/Test/UnitTest/UnitTest.sln` | Passed | 0 | 0 |
| `<VlppParser repo>/Test/UnitTest/UnitTest.sln` | Passed | 0 | 0 |
| `<VlppParser2 repo>/Test/UnitTest/UnitTest.sln` | Passed | 1 | 0 |
| `<Workflow repo>/Test/UnitTest/UnitTest.sln` | Passed | 0 | 0 |
| `<GacUI repo>/Test/GacUISrc/GacUISrc.sln` | Passed | 2 | 0 |

VlppParser was built with the VlppRegex wrapper from the VlppParser solution directory. VlppParser2 reported LNK4075 because the compiler test linked with both `/INCREMENTAL` and `/LTCG`. GacUI reported two C4566 warnings for character literals in `<GacUI repo>/Test/GacUISrc/UnitTest/TestRemote_Caret.cpp`. Downstream verification covered compilation and linking as requested.
