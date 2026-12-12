# Documentation style

Every chapter starts with a paragraph a 10-year-old can understand. Use short
sentences. Put one idea in each paragraph.

Define each technical term the first time it appears in a chapter. Link that
first use to `glossary.md#<term-anchor>`.

Never use “simply,” “just,” or “obviously.”

Use this chapter order:

1. Mental model: what the topic is and why it matters.
2. Walkthrough: how it works, step by step.
3. Exact specification: verified details, signatures, values, and behavior.

Put long exact specifications inside a collapsed `<details>` block.

Tables may have no more than four columns. Put longer reference material in
lists or collapsed `<details>` blocks.

`<abbr title="...">` definitions are an optional desktop bonus. The glossary
is the source of definitions and must work on phones.

Do not use ASCII art or text diagrams. Store diagrams as SVG files in
`docs/assets/`. Each diagram must have alt text and a caption.

Verify every statement about code against its source. Cite the source file and
line, or name a verified symbol. Mark unverified specifications “Needs
verification.”
