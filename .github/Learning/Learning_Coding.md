# !!!LEARNING!!!

# Orders

- Resolve extended lexer tokens from the exact winning opener [4]
- Preserve VlppRegex code-unit APIs while decoding complete Unicode scalars [3]
- Keep explicit regex template instantiations with their owning component [2]
- Use one pointer visitor for replacer expression nodes [1]

# Refinements

## Preserve VlppRegex code-unit APIs while decoding complete Unicode scalars

`T` is the encoded code-unit type. Both `RegexLexerWalker_<T>::WalkDFA` overloads, `WalkExtended` and `RegexLexerColorizer_<T>::Pass` accept one `T` per call. Buffer incomplete UTF-8 or UTF-16 input until a complete `char32_t` scalar is available. Copies of a walker or colorizer snapshot must preserve the pending units. The UTF-32 path consumes one unit directly.

In bounded scans, decode only through the supplied length and advance unrecognized input by the first scalar’s encoded width. Keep token spans, row and column endpoints, and callback offsets in the original input units. Valid, complete UTF input may remain a precondition for a bounded range. The const `IsClosedToken` probe saves and clears the walker’s entire decoder buffer and length, then restores both on every exit, including exceptions.

Select `IsClosedToken(pointer, length, mode)` for a bounded buffer. For zero-terminated wide input and an explicit mode, wrap the pointer with `WString::Unmanaged`. Keeping the pointer-and-length and string overloads lets plain integer bounds and Boolean modes resolve unambiguously.

## Keep explicit regex template instantiations with their owning component

When splitting a public header and implementation, keep `Regex.h` as the umbrella. Move aliases, section banners, declarations and definitions with their component. Put required forward declarations at the top and include complete types used by value. Compile each implementation with its own header first, then compare every public `extern template` signature with its one definition across all supported character types. Check the amalgamated translation unit for duplicate private specializations.

Use the singular `Template Instantiation` banner for the final group in each applicable source or header. Keep explicit specializations with their implementations. Verify the definition/input encoding combinations separately when those types vary independently.

## Use one pointer visitor for replacer expression nodes

The replacer parser and child nodes own `Ptr<Expression<T>>` values. `IReplacerExpressionVisitor<T>` accepts a pointer to each concrete node, and each node implements one `Apply` dispatch. The checker and formatter use the same interface and carry their own traversal arguments. Keep the data nodes inline and explicitly instantiate the exported parse, check and format operations.

## Resolve extended lexer tokens from the exact winning opener

Keep the winning DFA state and the end of its longest accepted opener. Openers with the same token ID can capture different delimiters. Construct the search from that exact slice and resume there, including any lookahead already read. An empty formatted delimiter closes at the opener. For complete input, a missing delimiter or zero-length token advances one Unicode scalar as an error. Incremental coloring can keep the token open across buffers. Call `extendProc` once the whole extended token is available, then report its intersection with the current color buffer.

Enumeration applies a caller’s edits to token ID, length and completeness before error coalescing, lookahead caching, filtering or coordinate updates. A clone with cached lookahead must reuse the same edited token. A temporary token collection may expire while its enumerator still uses the live lexer and input.

For contiguous input the enumerator and colorizer can advance the DFA directly, keep the latest acceptance and resolve the winning ID at the boundary. They can replay from the accepted offset without a speculative restart on every token. Both use `WalkExtended` for the delimiter. Keep the streaming walker’s restart behavior for callers that feed one unit at a time.
