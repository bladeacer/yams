# AGENTS.md

This file gives agents the rules and limits for work in the yams repository.

## Planning and verification skills

Use `../jh/SKILL.md` for planning, implementation, version suggestions, and
commit message suggestions. Use `../lccst/SKILL.md` for verification and commit
clustering. Read these paths directly when no skill is installed in the host.
A harness-installed skill or MCP server takes priority over the local files.

### Commit message conventions

These rules are the neutral starting point that the skills carry. A project
may add its own scopes and footers in its AGENTS.md, but it must keep these
rules.

Use Conventional Commits: `<type>(<scope>): <description>`.

- Keep the subject up to 72 characters. Start with a verb, end it without a
  full stop, and use British English.
- Choose the smallest honest type. A small docs, build, or tooling update gets
  `chore(docs)`, `chore(build)`, or `chore(tools)`, not `feat(docs)`. Reserve
  `feat` for a change that adds a capability for the user of the project.
- Never repeat the type as the scope. Write `docs: ...`, not `docs(docs)`.
  Omit the scope when it is plainly obvious, and use no scope when the change
  touches the whole repository.
- Name the scope from the scope table or the `commit.scopes` list that the
  project declares. Never invent a scope. A project with no table takes the
  top-level directory as the scope, and `config` for root config files.
- One component and one intent per commit. Split a change that touches two
  components into two commits. Explain why the change was needed. Never
  repeat what the diff shows.

### Suggesting a commit

Suggest a commit message. Do not run the commit yourself unless the user asks
for it, even when the change is complete and the tree holds the files. The
user reviews and confirms the message first.

After a user prompt that changes code, show `### <commit message>` for every
commit. One commit needs one heading, and it states why the scope fits. Several
commits need one heading each, with one staging-and-commit line per commit,
chained in order with `&&`, so a failed step stops the chain. Use the VCS that
the project uses.

Before the suggestions, run `git status --short` and read every unstaged
modification, staged entry, and untracked file. Put every path the change
produced into exactly one commit, including regenerated artifacts, so a run of
the chain leaves no work behind. A path that predates the change and is
unrelated stays out of the chain, and the suggestions name it as left alone.
Regenerated artifacts ride with the commit that triggers them.

