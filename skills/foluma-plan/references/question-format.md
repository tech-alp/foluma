# Foluma question format

Foluma shows a question as cards. The reader picks one, adds a note if they want, and sends all
answers together. It works in every document, also in one without a `foluma` fence.

```markdown
## Which corner should the check box have?
<!-- foluma-question:corner suggest=2 -->

One or two sentences that say what the choice changes.

- [ ] **Today** Outer 2 px, sharp inside.
  ![](corner-today.svg)
- [ ] **Soft** Outer 4 px, inner 2 px.
  ![](corner-soft.svg)
```

1. The heading is the question. The comment is on the very next line. The ID matches
   `[A-Za-z0-9_-]{1,64}` and is unique in the document.
2. `suggest=N` marks option N as your suggestion. Leave it out when you have none.
3. Give two or more options as one checklist. Bold text is the name, the rest says what it means.
4. A picture is a relative path on its own indented line. Pictures put the options side by side.
   Use them only when the choice is visual, and give every option one.
5. Never check an option, write ` answered` in the comment or add the quote yourself. They are the
   reader's: `[x]` is the choice, `answered` means it was sent, and a quote after the list is the note.
6. Run `foluma check FILE.md`. It reports a question that Foluma cannot show.
