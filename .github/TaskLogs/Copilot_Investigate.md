# !!!INVESTIGATE!!!

# PROBLEM DESCRIPTION

note that template instantiations do not include AST classes, as there are only data. You are required to use the&#x20;
/\*\*\*\*...
BLAHBLAH
...\*\*\*/
comment to group code in two new cpp files like others

# UPDATES

# TEST [CONFIRMED]

Use the reviewed grammar and examples in `<VlppRegex repo>/TODO_TASK.md`. Compile callers of the declared parser, checker and both formatter overloads before implementing them to reproduce the missing definitions.

Inspect the parsed nodes, literal coalescing, capture indices, separator forms and the anchor names owned by each expansion. Recheck a modified tree. Give each syntax error its own input and assert its original code and code-unit offset. Check parse-time and hand-built semantic errors for empty code and position -1. Set one-shot debugger breakpoints on the exception paths and run the parser tests.

Format real matches with both overloads. Compare the output, measured and filled lengths, terminal zero and buffer boundary for the header examples, missing captures, unequal lists, repeated anchors, nested bodies and separators, and supplementary characters. Exercise parse and check for all four encodings and both formatting overloads for all sixteen pattern and match type pairs.

Build Debug x64, run the complete unit suite, inspect the leak report and compare the explicit instantiation declarations and definitions. Inspect the section banners in both implementation files.

At revision `ddd51e0`, both new test files compiled. The Debug x64 linker reported 40 unresolved externals, covering parse and check for four character types and both format overloads for sixteen character-type pairs.

# PROPOSALS

- No.1 Parse replacer text and evaluate checked expansions with scoped visitors [CONFIRMED]

## No.1 Parse replacer text and evaluate checked expansions with scoped visitors

Read the replacer in its original encoding with a cursor. Collect adjacent literal text and escapes into one node. A mutable checking visitor collects distinct anchor names for the current body. A read-only formatting visitor uses the shortest participating capture list and passes its iteration index into the body. Nested expansions supply their own index. Use the regex's capture-name table to locate named lists in the match.

### CODE CHANGE

The five data nodes in `<VlppRegex repo>/Source/Regex/Replacer/RegexReplacerExpression.h` dispatch to mutable and read-only visitors inline. Parsing and checking live in `<VlppRegex repo>/Source/Regex/Replacer/RegexReplacerExpression.cpp`. Formatting lives in `<VlppRegex repo>/Source/Regex/Replacer/RegexReplacer.cpp`. Both implementations use the repository's three-line section banners.

Both parsers use the literal escape decoder in `<VlppRegex repo>/Source/Regex/AST/RegexParser.cpp`. The regex parser handles character-class and wildcard escapes separately. The grammar comment now describes each nested expansion starting at its own first capture.

The formatter resolves each distinct named capture against the supplied regex and caches its list for one traversal. Indexed access copies a captured substring directly into the output buffer. The string overload uses the measured length to preserve every code unit.

Registered both implementations and both tests in the Visual Studio project and its filters. Regenerated the tracked Linux source list and makefile from the project.

### CONFIRMED

The Debug x64 build finished with zero warnings and errors. All 325 cases in 12 files passed, including `<VlppRegex repo>/Test/Source/TestReplacerParser.cpp` and `<VlppRegex repo>/Test/Source/TestReplacer.cpp`. The Debug log ended at the passing case total with no CRT leak dump.

CDB ran all 63 parser cases with one-shot breakpoints on the three exception-throwing expressions and six syntax-error branches for each of the four character types. All 36 breakpoints fired and the final breakpoint list was empty. The tests checked the exception type, original code and code-unit offset for syntax errors, and empty code and position -1 for semantic errors.

The three header examples produced their documented outputs. Both unequal paired lists shortened to `[a-d]`. Repeated and nested anchors, missing groups, a skipped group before a participating group, and supplementary characters produced the same output through the buffer and string overloads. Empty output measured one element.

Compared the complete instantiation signatures in each header and implementation. All eight parser and checker signatures and all 32 formatter signatures have one matching declaration and definition. The explicit instantiation sections contain only functions. The four parser/checker sections and three formatter sections use the same banner delimiters as `<VlppRegex repo>/Source/Regex/RegexBase.cpp`.
