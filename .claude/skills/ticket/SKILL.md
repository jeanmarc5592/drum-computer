---
name: ticket
description: Turn the user's feedback on Drum Computer into Linear issues in the Backlog. Use when the user types /ticket or asks to file a bug, wish or idea. Files issues only, never fixes them.
argument-hint: <feedback>
---

# File feedback as Linear issues

Feedback: $ARGUMENTS

If this is empty, use the feedback from this conversation, or ask for it.

1. Read the docs that `AGENTS.md` lists, then check each point against the code. Find the likely cause of a bug, but change nothing.
2. Split the feedback into issues that each fit one pull request.
3. Search the Linear project "Drum Computer" (team `JEA`) for duplicates. If one exists, add the new details as a comment instead.
4. Ask the user only if you cannot tell what they mean. Write open product decisions into the issue.
5. Create each issue in **Backlog**, in English, with one label (Bug, Feature or Improvement):
   - Title: the problem or the wish, not the solution
   - What the user reported, and for bugs the steps, expected and actual behaviour
   - Findings: relevant files and the likely cause, marked as a guess if not confirmed
   - Acceptance criteria that can be tested
   - Open questions, if any
6. Reply with the issue ids, titles and open questions.

Never move an issue to Todo: that is the user's approval.
