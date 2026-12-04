# !!!INVESTIGATE!!!

# PROBLEM DESCRIPTION

The unit test seems to have 1 case failure, fix it

# UPDATES

## UPDATE

looks like it is MSVC's issue, before a full build the test case is crashed in my another computer, now it looks fine

# TEST

Ran the full Windows unit test suite at `add8a17` with MSVC.

| Configuration | Result |
| --- | --- |
| Debug x64 | All 359 cases passed in eight consecutive runs. |
| Release x64 | All 362 cases passed. |
| Debug Win32 | All 359 cases passed. |
| Release Win32 | All 362 cases passed. |

A fresh checkout with LF line endings and no prior build outputs also passed all 362 Release x64 cases.

# PROPOSALS

A full rebuild cleared the crash on the reporting machine. Stale build outputs are a possible explanation. The exact cause in the earlier executable remains unknown.
