In previous `TODO_TASK[234]?.cpp` a new feature is introduced, but `RegexLexerWalker` and `RegexTokens` duplicated the implementation.
I would like you to make `RegexTokens` to use `RegexLexerWalker` so that all lexical analyzing algorithm details belong to `RegexLexerWalker`.
Before and after the work, you should run Release|x64 for 10 times, and remember the `RegexTokens` performance test time cost, and report.
