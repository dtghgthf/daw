# Style guide

This guide applies to everything a user or reader sees: the user interface, language files,
documentation, code comments and commit messages. It keeps them free of the patterns that make
generated text and design recognisable.

The patterns below come from research on AI-generated text and design (sources at the end). A
single pattern proves nothing; people use them too. The problem is the pile-up, so each one is
avoided by default.

## Writing

### Say it directly

- Use "is" and "are". Not "serves as", "stands as", "represents", "boasts" or "features" when
  "is" or "has" fits.
- Name the concrete thing: a number, a name, an action. "Latency drops from 10 ms to 3 ms", not
  "significantly improved performance".
- Don't inflate significance. Leave out "pivotal", "crucial", "key", "a testament to",
  "plays a vital role".
- Don't explain why something matters unless the reader needs it to decide or act.
- Don't attribute vaguely ("experts say", "studies show"). Name the source or leave it out.

### Words to avoid

Filler and buzzwords, never used: delve, tapestry, testament, underscore, showcase, leverage,
empower, unlock, elevate, streamline, seamless, cutting-edge, game-changer, robust (as praise),
comprehensive (as praise), "in today's world", "it's worth noting", "it's important to note".

Allowed only with a precise, checkable meaning: reliable, significant, critical, powerful,
efficient, intuitive. "Reliable" in particular is overused by the model writing most of this
project's text.

### Sentence patterns to avoid

- Constructed contrasts: "not only ... but also", "it's not X, it's Y", "more than an X, it's a
  Y", "rather than relying on X".
- Reflexive groups of three adjectives or phrases.
- Trailing interpretation: "..., highlighting its importance", "..., which shows how ...".
- Closing summaries that repeat what was just said ("In summary", "Overall").
- Chat residue: "Certainly", "Great question", "I hope this helps", "Let me know if ...".

Let the content decide the length of a sentence. Don't pad short facts and don't cut reasoning
into slogans.

### Punctuation and formatting

- No dashes as a stylistic device: no em dash or en dash between clauses, and no spaced hyphen in
  their place. Use a comma, colon, full stop or parentheses. A plain hyphen in compact ranges
  ("2-3") is fine.
- Headings and labels in sentence case: "Add bus", not "Add Bus".
- Bold only for a term the reader must not miss. No bold lead-ins on every list item.
- No emoji.
- Lists for things that are lists. Reasoning goes in sentences.

### User interface text

- Every user-visible text comes from a language file. English is the source language; German
  follows as a second file.
- Buttons and menu items say what happens: "Delete track", not "OK"; "Record", not "Start".
- One term per concept, everywhere. Established audio terms stay as musicians know them: bus,
  send, insert, sidechain, plugin.
- Messages say what happened, why if known, and what the user can do. No blame, no filler
  apologies, no exclamation marks.
- No marketing tone inside the application: nothing is "powerful", "amazing" or "magic".

### German text

Applies to the German language file once it exists.

- Technical terms that are common in German studio practice stay English: Bus, Send, Insert,
  Plugin, Sidechain, Routing. Everything else is German: "Einstellungen", not "Settings";
  "prüfen", not "checken".
- Avoid: "In der heutigen Zeit", "vielfältige Möglichkeiten", "integraler Bestandteil",
  "auf das nächste Level heben", "nahtlos", "spannend", "revolutionieren".

### Documentation and commit messages

- Start with the content. A one-line note on what a document covers is enough as an opening.
- Commit messages use concrete verbs (add, remove, fix, rename, move) and say what changed.
  "Improve" or "update" only with a concrete object.

## Design

### Direction

Functional, with style: simple, modern and flat, with the information density a mixer with many
channels needs. The owner likes the principles of Ableton Live's interface. We follow those
principles and don't copy its appearance:

- Flat surfaces. No gradients, shadows, glow or textures.
- A restrained palette: neutral surfaces and few accent colours.
- Colour always carries meaning: track colours chosen by the user, states such as record, mute
  and solo, levels in meters. Colour is never decoration.
- Small, clear type in one typeface family with few sizes and weights. Values use tabular
  figures so that changing numbers don't jitter.
- Controls are drawn simply and consistently: dials as arcs, flat faders, rectangular buttons, in
  a few fixed sizes on one grid.
- Grouping comes from alignment and spacing, not from boxes and borders around everything.
- Every colour, size and the typeface come from theme config files. The shipped default theme
  follows this guide.

The typeface and the default colours are chosen in a design step of their own, before the user
interface grows beyond the development build. Until then the development build uses JUCE's
default look with colours from `config/themes/default.json`: the background of windows and menus
is #1A2FBF, with JUCE's white text on it (9.5:1), and the accent colour is #FFFFFF, with black
text and marks on it (21:1).

### Patterns to avoid

- A typeface used because it is the default rather than chosen (Inter is the common case), or
  several typefaces mixed.
- Gradients of any kind, especially purple to blue, and gradient text.
- Glow, neon, drop shadows for depth, frosted glass and blur.
- Skeuomorphic 3D knobs, glossy highlights, fake metal or wood.
- The same large corner radius on everything. Corners are square or slightly rounded, consistent
  per element type.
- Cards and frames around every group.
- Emoji as icons, mixed icon styles. Icons come from one set with one stroke weight, and appear
  only where a symbol is clearer than a word.
- Decorative motion: fade-ins, pulsing, bouncing. Motion shows a change of state and lasts at
  most 150 ms.
- Meters, waveforms or spectrum displays used as decoration.
- Views without empty, loading and error states.

### Accessibility

Text contrast is at least 4.5:1 (WCAG AA). This applies to every theme we ship.

## Sources

- Wikipedia, [Signs of AI writing](https://en.wikipedia.org/wiki/Wikipedia:Signs_of_AI_writing)
- Juzek and Ward, [Why does ChatGPT "delve" so much?](https://arxiv.org/abs/2412.11385)
- t3n, [KI-Texte erkennen: Floskeln, Buzzwords, Gedankenstriche](https://t3n.de/news/ki-texte-erkennen-floskeln-buzzwords-gedankenstriche-chatgpt-1745388/)
- t3n, [KI-Texte erkennen: Phrasen von ChatGPT und Claude](https://t3n.de/news/ki-texte-erkennen-phrasen-chatgpt-claude-1766310/)
- Laith, [Anti AI slop ban list](https://github.com/Laith0003/ux-skill/wiki/Anti-AI-slop-ban-list)
- Kosta Canatselis, [Spot the slop: a UI designer's guide to fixing AI defaults](https://world.hey.com/kostac/spot-the-slop-a-ui-designer-s-guide-to-fixing-ai-defaults-4c448c9c)
