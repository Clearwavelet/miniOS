# miniOS Engineering Rules

## Build and test

- Never run repeated make commands without a relevant source,
  configuration, dependency, or environment change.
- Never wrap make in an automatic retry loop.
- Compile once and extract the first actionable error.
- Prefer incremental builds and targeted tests.
- Do not run the complete test suite after every small change.
- Set a timeout for QEMU tests and long-running commands.

## Debugging

- After two unsuccessful attempts at the same issue,
  reconsider the current hypothesis.
- After three unsuccessful attempts, consult authoritative
  documentation or upstream source code using web_search.
- Before investigating complex architecture problems,
  verify simpler interface and argument mismatches.
- For syscall failures, compare the user-space wrapper,
  register assignments, trap frame, syscall dispatcher,
  and kernel implementation.
- Never assume a successful build means correct runtime behavior.

## Internet research

- Use web_search proactively for unfamiliar APIs,
  architecture details, build systems and upstream behavior.
- Prefer official documentation and upstream source code.
- If fetch_content fails, try direct source retrieval.
- Do not repeatedly guess external API definitions.

## Context management

- Maintain a persistent STATUS.md.
- Record working features, failing tests, confirmed bugs,
  ABI conventions and rejected hypotheses.
- Update it before context compaction.
- Read it again after context compaction.
- Preserve the user's instructions about testing efficiency
  and internet research.

## Progress

- Define a concrete acceptance test for every milestone.
- If no measurable progress has been made for 15 minutes,
  stop repeating the current strategy and reassess.
- Split large file modifications into smaller edits.