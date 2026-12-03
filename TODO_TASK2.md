`TODO_TASK.md` has completed, you need to finish the follow up tasks.

The first one is about verifying if `TestReplacerParser.cpp` covers all cases.
You are going to place break points to every `throw` statement in `ParseReplacerExpression` in `RegexReplacerExpression.cpp` only.
Run the unit test with debugger, when one break point is hit remove it.
After finishing the unit test you can check if any break point is leaving, it means uncovered stuff. Add test cases to `TestReplacerParser.cpp` if such.

The second one is about adding more test cases to `TestReplacer.cpp`.
This is to verify nested list expansion expression.
One list expansion may has another list expansion inside, and the outer one may share some list anchors with the inner one.
Make test cases about this according to the specification written in `RegexReplacerExpression.h`.

The third one is an enhancement to `RegexLexer_<T>`.
Currently it accepts a list of strings, a new constructor is added, meanwhile keeping the old one, but change its implementation so that they both call a shared initialization function.

The old constructor accepts a list of strings, its elements are regular expressions. Those regular expression should be pure so that each one could generates DFAs, and multiple DFAs will join and make a new DFA to speed up the tokenizer performance.

The new constructor extends the ability to tokenize something like C++'s raw string literal.
For example, if we want to recognize `R"abc(def)abc"`,
we define a token `R"[^(]*\(`,
and when a token is recognized, we parsed it using `R"(?[^(]*)\(`.
We take the match and format it using `\)(<$0>)"`, which prints `)abc"`.
And then we search the first occurance of `)abc"`. If it is found, the token ends there. If it is not found, the token is treated as failure.
Even when the original part of `R"abc(` is recognized, we now skip `R` as a failed recognization, this behavior is the same to the original version.

Now we want a new data strcutrure in the new constructor:
```C++
struct RegexTokenDefinition
{
    WString     tokenRegex;
    WString     trailingReplacer;
};
```
When `trailingReplacer` is empty, this token is pure. When `trailingReplacer` is not empty, the token goes the new feature above, we call it "extended token".

A pure token should be pure, pure here means `Expression::HasNoExtension` should return true.

An extended token should only be allowed to use limited extension, means `Expression::CanTreatAsPure` should return true, which only allows capturing.
In `Regex_<T>::Regex_` you can see that a false `HasNoExtension` but true `CanTreatAsPure` still construct a pure state machine.

I would suggest you holds a list of optional regex+replacer for extended tokens:
- Pure token gets empty.
- Extended token gets the data.
- It is a list of `Nullable<RegexExtendedToken>`.
```C++
struct RegexExtendedToken
{
    Regex<T>                        tokenRegex;
    Ptr<replacer::Expression<T>>    trailingReplacer;
};
```
When a token is recognized, it reads the token index and use the index to check this list, if it is not empty, follow the extended token route.

The new constructor accepts a list of `RegexTokenDefinition`, if all `trailingReplacer` is empty it works like the old constructor.
You are going to Update `TestLexer.cpp` and `TestColorizerExtended.cpp`, to use this new feature to parse:
- C++'s raw string literal, supports `R` and `LR`.
- C++'s multiline comment, although it could be implemented without the new feature, but you can use `///*` and `/*//` to create the token. This test case is for testing an extended token without actually using any capturing.
Add a few some other tokens, don't only recognize these two.
Follow existing test cases in these two files to keep them neat. Existing test cases should require no update because we don't delete the old constructor.
