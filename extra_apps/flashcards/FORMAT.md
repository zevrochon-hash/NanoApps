# Flash Cards deck format

Put `.md` files in `/Data/FlashCards` on the iPod, or in subfolders.
Each folder shows up in the app. Tap a folder to open it, then tap a deck
to study it. On first run the app writes this guide as `HOWTO.txt` and a
`Sample Deck.md` into that folder.

## Deck file

A deck is a markdown file of up to 16 KB with up to 80 cards.

```markdown
# Deck Title

Q: What is the capital of France?
- [ ] London
- [x] Paris
- [ ] Berlin
- [ ] Madrid

Q: The Sun is a star.
- [x] True
- [ ] False
```

- Start a card with `Q: ` and write the question on that line.
- Put each answer on its own line: `- [ ] text` for a wrong answer and
  `- [x] text` for the right answer.
- A card needs 2 to 4 answers with exactly one `[x]`.
- Two answers `True` and `False` make a true/false card.
- Lines under the question or an answer are joined to it with a space.
  Use that for long questions or answers.
- Put a blank line between cards. Cards with a format error are skipped.
- `# Title` at the top sets the deck name. Without it, the file name is
  the deck name.
- Text may use `**bold**` and `*italic*` markdown.

## Math (LaTeX)

Wrap math in `$` signs:

```markdown
$x^2 + y^2 = r^2$
$\frac{1}{2} + \frac{1}{3} = \frac{5}{6}$
$\sqrt{a^2 + b^2}$
$H_2O$, $E = mc^2$, $\alpha + \beta = \pi$
```

Supported inside `$...$`: `^` and `_` scripts, `\frac{a}{b}`, `\sqrt{x}`,
`\left( \right)`, `\text{...}`, and the symbols and Greek letters
`\times \div \pm \le \ge \ne \approx \equiv \to \infty \pi \alpha \beta
\gamma \delta \epsilon \theta \lambda \mu \rho \sigma \tau \phi \omega
\Delta \Sigma \Omega \sum \int \in \partial \cdot \ldots`.

## Modes and progress

- **Practice** goes through every card in file order. Each answer is
  marked right or wrong at once, then tap Next.
- **Custom Test** picks 5, 10 or all cards in random order. Answers are
  marked at the end. The best test score is kept per deck.
- The deck page shows seen cards and the best test score. Progress is
  saved to `/Data/FlashCards/.progress`. Use "Reset progress" on the deck
  page to clear one deck's record.
