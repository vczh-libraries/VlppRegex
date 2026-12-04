# !!!INVESTIGATE!!!

# PROBLEM DESCRIPTION

Looks like we could just delete it, as there will be no difference calling the first `IsClockedToken`. The ambiguous could be resolved by also deleting the last one, users will be required to run `WString::Unmanaged` by themselves. Do it, commit and push

# UPDATES

# TEST [CONFIRMED]

Check the public declarations of `RegexLexerWalker_<T>::IsClosedToken` in `<VlppRegex repo>/Source/Regex/RegexLexerWalker.h`. The two intended input forms are a buffer with a `vint` length and an `ObjectString<T>`, each with an optional mode. Exercise plain integer and `vint` bounds on nonterminated buffers, both modes on an explicitly wrapped zero-terminated string, and empty input. Run the x64 unit tests and check the Debug leak output.

Before the change, the header declared four overloads. The integral template forwarded to the bounded overload, and the pointer-and-mode overload wrapped the pointer with `ObjectString<T>::Unmanaged`. The baseline Debug suite passed 359 cases in 14 files.

# PROPOSALS

- No.1 Keep the bounded buffer and string overloads [CONFIRMED]

## No.1 Keep the bounded buffer and string overloads

Use the existing `vint` parameter for integer lengths. Callers with zero-terminated text can pass an unmanaged string to select the mode explicitly.

### CODE CHANGE

Removed the integral-length template and the zero-terminated pointer-and-mode overload from `<VlppRegex repo>/Source/Regex/RegexLexerWalker.h` and the latter's definition from `<VlppRegex repo>/Source/Regex/RegexLexerWalker.cpp`. The string overload documents how to wrap a pointer. The tests in `<VlppRegex repo>/Test/Source/TestLexerExtended.cpp` use `WString::Unmanaged` for zero-terminated input and exercise plain integer bounds directly.

### CONFIRMED

Before the callers were migrated, MSVC reported C2666 at all nine former pointer-and-mode calls. The final source has exactly two declarations and two definitions. The nonterminated `abb!` buffer remains open at integer length 3 and closes at length 4. For zero-terminated `/*`, the unmanaged string closes in DFA mode and stays open in extended mode.

Debug x64 passed 359 of 359 cases in 14 files with no CRT leak report. Release x64 passed 362 of 362 cases in 15 files. Both builds reported zero warnings and zero errors.
