# Style guide

This guide applies to everything a user or reader sees: the user interface, language files,
documentation, code comments and commit messages. It keeps them free of the patterns that make
generated text and design recognisable.

The patterns below come from research on AI-generated text and design (sources at the end). A
single pattern proves nothing; people use them too. The problem is the pile-up, so each one is
avoided by default.

Every visible decision (a word, a colour, a typeface, a motion) has a reason someone can name. "It
was the default" is not a reason. A pattern may be used on purpose when the reason is written
down, in the document concerned or in the commit message.

A pattern is fixed by rethinking the sentence or the element, not by swapping words. Swapping only
creates the next pattern: models that avoid the dash write chains of commas instead.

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
- Commit to a statement. Piled-up hedges ("can", "might", "in many cases", "depending on the
  context") hide what is meant. Real uncertainty is named once and plainly.
- Say a thing once. Each sentence tells the reader something the previous one didn't.

### Words to avoid

Filler and buzzwords, never used: delve, tapestry, testament, underscore, showcase, leverage,
empower, unlock, elevate, streamline, seamless, cutting-edge, game-changer, robust (as praise),
comprehensive (as praise), intricate, foster, multifaceted, vibrant, revolutionary,
groundbreaking, ultimate, "navigate the complexities", "in today's world", "it's worth noting",
"it's important to note".

Allowed only with a precise, checkable meaning: reliable, significant, critical, powerful,
efficient, intuitive. "Reliable" in particular is overused by the model writing most of this
project's text.

### Sentence patterns to avoid

- Constructed contrasts: "not only ... but also", "it's not X, it's Y", "more than an X, it's a
  Y", "rather than relying on X".
- Reflexive groups of three adjectives or phrases.
- Trailing interpretation: "..., highlighting its importance", "..., which shows how ...".
- Closing summaries that repeat what was just said ("In summary", "Overall").
- A staged reveal before the point: "Here's the thing:", "The catch?", "The real question is:".
  Say the point.
- Fragments as a habit ("One input. One bus. Done.") and runs of sentences of the same length.
- Metaphors that sound good and explain nothing ("a bridge between", "the heart of"). A metaphor is
  used only when it explains something that is hard to say without it.
- Chat residue: "Certainly", "Great question", "I hope this helps", "Let me know if ...".

Let the content decide the length of a sentence. Don't pad short facts and don't cut reasoning
into slogans.

### Punctuation and formatting

- No dashes as a stylistic device: no em dash or en dash between clauses, and no spaced hyphen in
  their place. Use a comma, colon, full stop or parentheses. A plain hyphen in compact ranges
  ("2-3") is fine.
- Headings and labels in sentence case: "Add bus", not "Add Bus". Language files keep sentence
  case even where a theme draws short control labels in uppercase.
- Bold only for a term the reader must not miss. No bold lead-ins on every list item.
- No emoji.
- Lists for things that are lists. Reasoning goes in sentences.
- No placeholders in finished text: "Lorem ipsum", "[Name]", "XX", "TBD".

### User interface text

- Every user-visible text comes from a language file. English is the source language; German
  follows as a second file.
- Buttons and menu items say what happens: "Delete track", not "OK"; "Record", not "Start".
- One term per concept, everywhere. Established audio terms stay as musicians know them: bus,
  send, insert, sidechain, plugin.
- Messages say what happened, why if known, and what the user can do. No blame, no filler
  apologies, no exclamation marks.
- No marketing tone inside the application: nothing is "powerful", "amazing" or "magic".
- Values: negative numbers use the minus sign (−6.0 dB), not a hyphen. A number and its unit are
  joined by a non-breaking space (U+00A0) and never break across lines.

### German text

Applies to the German language file once it exists.

- Technical terms that are common in German studio practice stay English: Bus, Send, Insert,
  Plugin, Sidechain, Routing. Everything else is German: "Einstellungen", not "Settings";
  "prüfen", not "checken".
- Avoid: "In der heutigen Zeit", "vielfältige Möglichkeiten", "integraler Bestandteil",
  "auf das nächste Level heben", "nahtlos", "spannend", "revolutionieren", "Darüber hinaus",
  "Vor diesem Hintergrund", "Im Kern", "maßgeblich", "essenziell", "ganzheitlich".
- Watch for loan translations of the English words above: "eintauchen in", "freischalten",
  "befähigen".
- German quotation marks „…“, and a non-breaking space between number and unit ("5 %",
  "3 ms").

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
- Small, clear type: one typeface for text and one monospace typeface for values, with few sizes
  and weights. The monospace typeface keeps changing numbers from jittering.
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
  typefaces mixed beyond the text typeface and the value typeface.
- Gradients of any kind, especially purple to blue, and gradient text.
- Glow, neon, drop shadows for depth, frosted glass and blur.
- Skeuomorphic 3D knobs, glossy highlights, fake metal or wood.
- The same large corner radius on everything. Corners are square or slightly rounded, consistent
  per element type.
- Cards and frames around every group.
- Emoji as icons, mixed icon styles. Icons come from one set with one stroke weight, and appear
  only where a symbol is clearer than a word.
- The next default. Avoiding one default tends to land on the next: the warm editorial look
  (cream background, high-contrast serif, terracotta accent), neon cyan on near-black (common in
  audio software), or a typeface that generated designs keep choosing (Anthropic's frontend design
  guidance names Space Grotesk). Such a choice needs a reason that wouldn't fit any other product.
- Monospace or uppercase as a "technical" look. Monospace is for values, where equal widths have a
  function. Uppercase with letter-spacing only for short control labels, never for running text.
- Pure #000000 and #FFFFFF without a reason. Text and surfaces use slightly tinted tones. A theme
  that uses pure values has its reason in the document that describes it or in its commit. The
  development theme is exempt until the design step.
- Everything centred. Text is left-aligned, numbers in columns right-aligned; only short single
  lines are centred.
- The same spacing everywhere. Spacing comes from a fixed scale, and the more separate two groups
  are, the more space lies between them.
- Decorative fillers: an icon in a circle above each heading, an accent bar under or next to
  headings, a coloured line along the left edge of a panel.
- Decorative motion: fade-ins, pulsing, bouncing. Motion shows a change of state and lasts at
  most 150 ms. Every transition between states uses a named curve and a duration step from the
  theme, never linear movement or one easing for everything. Motion that follows time or level,
  such as the playhead or a meter's fall-off, moves at its true rate.
- Meters, waveforms or spectrum displays used as decoration.
- Mockups and demos with invented round numbers ("10,000+") or charts without real data. Example
  values look like a real session.
- Views without empty, loading and error states.
- Controls that look like a component library's defaults, JUCE's default look included, once the
  design is chosen.

### Mockups and assets

- A mockup or sketch that shows colour or type follows this guide before anyone sees it. A
  sketch that only tests technique looks like a test image: greys, a grid and labels saying what
  is tested.
- Every font, icon set or other asset that ships is listed with its source and licence in
  architecture.md, section Dependencies, before it is used, and its licence text ships with it
  where the licence requires that. A licence that forbids redistribution through a public
  repository rules the asset out.

### Accessibility

Text contrast is at least 4.5:1 (WCAG AA). Symbols and the outlines of controls are at least 3:1.
This applies to every theme we ship.

## Sources

- Wikipedia, [Signs of AI writing](https://en.wikipedia.org/wiki/Wikipedia:Signs_of_AI_writing)
- Juzek and Ward, [Why does ChatGPT "delve" so much?](https://arxiv.org/abs/2412.11385)
- t3n, [KI-Texte erkennen: Floskeln, Buzzwords, Gedankenstriche](https://t3n.de/news/ki-texte-erkennen-floskeln-buzzwords-gedankenstriche-chatgpt-1745388/)
- t3n, [KI-Texte erkennen: Phrasen von ChatGPT und Claude](https://t3n.de/news/ki-texte-erkennen-phrasen-chatgpt-claude-1766310/)
- Laith, [Anti AI slop ban list](https://github.com/Laith0003/ux-skill/wiki/Anti-AI-slop-ban-list)
- Kosta Canatselis, [Spot the slop: a UI designer's guide to fixing AI defaults](https://world.hey.com/kostac/spot-the-slop-a-ui-designer-s-guide-to-fixing-ai-defaults-4c448c9c)
- Anthropic, [Improving frontend design through skills](https://claude.com/blog/improving-frontend-design-through-skills)
- pixelslop, [AI slop pattern catalog](https://cdn.jsdelivr.net/npm/pixelslop@0.3.8/dist/skill/resources/ai-slop-patterns.md)
- Refero, [Anti-AI-slop guide](https://raw.githubusercontent.com/referodesign/refero_skill/f78b4eccf112d7a179b92afeafdd7e8684560ac2/references/anti-ai-slop.md)
- School of Motion, [Keyframes, easing and presets in After Effects](https://www.schoolofmotion.com/blog/guide-after-effects-menus-animation)
