investigate repro TODO_TASK[2345]?.cpp has been finished, now its time to refactor RegexLexerWalker.
During previous works all token processing works are given to RegexLexerWalker, although works are not duplicated in RegexTokens and RegexColorizer, but it is duplicated inside RegexLexerWalker.
Here we are focusing on ScanOpener, FindPostfix and ReadToken which take const T* input, vint length as parameters: They are only used in RegexTokens or RegexColorizer, so move these functions back to their only calling class. Now instead of keeping their implementation, they should discard them completely and use RegexLexerWalker_'s functions which consume single code point. That's the meaning of not duplicating implementations.
Add XML comment for HasExtendedTokens and GetFinalToken
Before and after the work, you should run Release|x64 for 10 times, and remember the `RegexTokens` performance test time cost, and report.
