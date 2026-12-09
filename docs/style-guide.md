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
- Every colour, size and typeface comes from theme config files. The default theme follows this
  guide; another shipped theme departs from it only where its description under Shipped themes
  says why.

The design below was chosen in rounds of mockups in December 2026.

### Type

- Space Grotesk for names, headings, menus, dialogs and control labels. Necto Mono for every
  value: levels, pan, tempo, time, bars, frequencies and the numbers in a progress message. Both
  are under the SIL Open Font License and ship with the application.
- Space Grotesk is a typeface generated designs keep choosing (see Patterns to avoid). The owner
  keeps it for its licence, and because Necto Mono for values and the Console theme give the pair
  a look of its own.
- Sizes: 10, 11, 13, 16, 24 and 48 px. Running text is 13, dense lists and mixer values 11,
  control labels 10, headings 16, view titles and transport readouts 24, large readouts 48.
- Space Grotesk weights: Regular (400) for text, Medium (500) for control and button labels,
  SemiBold (600) for headings and bus names. Necto Mono has one weight.
- Short control labels next to a control ("PAN", "WIDTH") are drawn in uppercase with 6 %
  letter-spacing, and so are the group labels of the routing matrix and the section headers of
  menus ("INPUTS"). The language file keeps them in sentence case.

### Colour

- Every theme defines the same roles: background, panel, menu, three line strengths, hover, text,
  secondary text, selection, the states mute, solo, arm, record and clipping, invalid input, three
  meter colours, the colours of a message and the text on clips. The values of the shipped themes
  are under Shipped themes.
- The selection colours mark what is chosen or comes next: the name area of the selected track,
  a selected item in a list, the menu item under the pointer, the main action of a view and the
  band that says the faders set sends.
- An active mute, the button "On faders" while it is on and a message that needs an action are
  inverted: the surface takes the text colour and the text takes the surface colour. They stand
  out without another colour.
- Controls keep their own surface: the background colour, the selection surface for the main
  action, or their state colour when on. A selected or hovered row changes only the space around
  them. A control under the pointer shows it with a 2 px outline inside its edge instead of the
  hover colour: in the strong line colour, on a selection surface in the selection text colour,
  and in its state's text or symbol colour when on. Their states and contrasts stay the same
  everywhere.
- Red is never text. It appears as a fill or a symbol (record), as an outline (arm, invalid input)
  or as a small square marker in a message.
- Meters are stepped, without gradients: the low colour up to −6 dBFS, the high colour up to
  0 dBFS, the clipping colour above. The peak segment holds for 1.5 s, the level falls at about
  48 dB per second, and the clipping indicator stays on until it is clicked.
- Track colours are the same twelve in every shipped theme, each with dark text (#0B0B0B) on it at
  8:1 or more: #FF8F7A, #FFB066, #FFDD66, #C8E86A, #7FDF9C, #66D9D2, #7CC2FF, #A8B2FF, #C9A0FF,
  #F59AD6, #D6D3CC, #B9A58A. They fill clips and mark a track with a stripe in its header and at
  the top of its channel strip. They never colour a whole view.
- White is tinted: #F4F5FF.

### Grid and shapes

- The base unit is 4 px. Spacing comes from 4, 8, 12, 16, 24 and 32 px.
- Controls are 16 px high in track headers and channel strips, 20 px for other state buttons, and
  24 px for text buttons, fields and the transport.
- Corners: 0 for surfaces, meters and faders; 2 px for buttons, clips and fields.
- Separators and outlines are 1 px unless this guide says otherwise. Keyboard focus is a 1 px
  outline in the strong line colour, 2 px away from the control; on a selection surface it takes
  the selection text colour.

### Controls

- Fader: a 2 px track with a 2 px line as the cap, 28 px across. The taper follows a mixing desk:
  0 dB at three quarters of the travel, +6 dB at the top. Double-click sets 0 dB; Shift moves in
  finer steps.
- Dial: an arc over 270° with a 2 px stroke and a pointer line, 20, 24 or 32 px across. Values with
  a centre, such as pan, fill from the top; all others from the lower left. Dragging up or down
  changes the value; double-click sets the default.
- Buttons and fields have an outline in the strong line colour, the only line strength that
  reaches 3:1; quiet buttons have none. Mute, solo and arm carry a letter; record, play and stop a
  symbol. Text buttons come in three kinds: the main action (at most one per view), a normal one
  with an outline and a quiet one.
- Track header: the track colour as a 3 px stripe over the full height, then name, input and
  level, then mute, solo and arm. It is 40 px high in the arrangement. A muted track shows its name
  in the secondary text colour while it isn't selected. Bus names are SemiBold.
- Clip: filled with the track colour, with its name and its content (waveform or notes) in the
  dark clip text colour. A selected clip has a 2 px outline 1 px away from it; a muted clip shows
  only an outline, its name and its content in the secondary text colour.
- Channel strip: 68 px wide. From the top: colour, name, input and output, three insert slots (empty
  ones stay as a faint line so that strips line up), sends, the button "On faders" (track strips
  keep its space free), pan, fader with stereo meter, value, mute, solo and, on track strips, arm.
  Pan shows its value below the dial as L35, C or R25. A bus strip shows Pre and Post for the tap of
  its sends where a track shows its input. The output of a track or bus is a button in the secondary
  text colour, "→ Master", whose menu offers the master, the buses under a heading (a bus that feeds
  the strip or takes a send from it is disabled), "No output" and "Routing…"; a bus without output
  names its hardware outputs instead. The master strip is 96 px wide, has no sends and stays at the
  right edge while the channels scroll. The buses follow the tracks, or stay at the right edge left
  of the solo bus while the mixer's menu sets "Keep buses at the right". The plus after the last
  strip opens a menu with "Add track…" and "Add bus"; a new bus is named "Bus 1", "Bus 2" and so on.
  The solo bus has a strip of its own left of the master, hidden until the mixer's menu shows it:
  PFL and AFL, the button Clear, in the solo colours while a solo is on, the listening level as its
  fader, and the meter.
- Meter: two bars of 4 px with 1 px between, in 2 px segments with 1 px gaps, from the bottom of
  the scale in the controls config up to 0 dBFS. Segments from the high threshold on take the high
  colour. The highest level of the last moment stays lit. A 4 px clipping indicator above each bar
  lights in the clipping colour until a click on the meter resets it.
- Icon button: 24 px square with the outline of a text button and the 16 px icon in the text
  colour. Its tooltip names its action.
- Call-out: a short form that points at what opened it, drawn like a menu. Its buttons close it,
  and so do a click outside and Escape.
- Settings window: a sidebar of 168 px lists the pages in 24 px rows. An area with several pages
  is a heading in the secondary text colour that can't be chosen, with its pages indented by
  12 px. The chosen page is on the selection surface.
- Sends: a 20 px row "Sends" with the number of sends above −∞ folds out one 28 px row per bus, with
  the bus name in the secondary text colour, the value and a line for the level that follows the
  fader's taper. Dragging to the right raises the level; Shift moves in finer steps; double-click
  sets 0 dB. A bus the strip doesn't send to shows −∞ in the secondary text colour. A bus strip
  leaves its own row empty, and a row whose bus feeds this strip, directly or through others, or is
  its output can't be raised and draws its line in the faint line colour. While one strip is open,
  every strip keeps the space free so that the faders stay at one height. Alt-click on a row "Sends"
  opens the sends of all strips, or closes them all if any is open.
- Sends on faders: the button "On faders" of a bus makes the faders of every strip that can send
  to that bus set the sends to it; the other strips, the bus itself included, keep their own
  level. The button stays inverted while it is on. A band in the selection colours above the
  mixer names the bus and offers the way back, with its button drawn in the selection text
  colour. Below each switched fader the strip's own level stays visible in the secondary text
  colour. While the bus takes its sends before the fader, pan switches too and sets the send's
  pan, with the strip's own pan below its value in the secondary text colour; after the fader a
  send follows the strip's pan.
- Routing matrix: sources in rows, destinations in columns, both grouped. Cells are 24 px, and a
  connection is a filled 8 px square in the text colour. Row headers are 180 px wide, column
  headers 120 px high with the names reading upwards. The row and the column under the pointer are
  highlighted. A right-click on a connection opens a fader for its level in a call-out, with the
  taper, double-click and Shift of the channel strip's fader.
- Menu: on the menu colour with an outline in the strong line colour, without shadow. The chosen
  option carries a small square.
- Plugin chain: per plugin its name, preset, an on switch, an Edit button that opens the plugin's
  own editor in a window of its own, and the parameters the plugin reports, as dials.

### States

- Empty: says what is missing and offers the next step as a button ("Add track").
- Loading: shows progress in real numbers and the item being worked on ("34 of 212, now: …"),
  never a spinner.
- Error: says what happened, what was kept and what the user can do.

### Motion

Transitions between states use the curve "snap", cubic-bezier(0.2, 0, 0, 1): 80 ms for small
changes such as hover, 150 ms for larger ones. One curve is enough because every transition so
far changes a state in place and lasts at most 150 ms; at that length a second curve can't be told
apart. A transition that moves something across the screen, such as a panel sliding in, gets a
curve of its own.

"snap" is the standard easing of Material Design 3, the default of Android's Material Components,
and so an exception to Patterns to avoid. The owner compared it in December 2026 with three curves
of our own (one with an immediate start, one with a hard stop, one in three steps) and kept it,
because of the four it felt the most direct and settled most cleanly.

### Icons

Icons come from Lucide (ISC licence) with a stroke width of 2 px on Lucide's 24 px grid, scaled
with the icon. The owner chose it for its licence, its single stroke width and a set large enough
for later views.

### Shipped themes

Neutral dark is the default theme. Console ships beside it.

| Role | Neutral dark | Console |
|---|---|---|
| Background | #16171B | #1A2FBF |
| Panel | #1B1C21 | #1A2FBF |
| Menu | #23252C | #1A2FBF |
| Line: faint, normal, strong | #212329, #2C2F37, #ECEDEF | #F4F5FF at 10 %, 25 %, 100 % |
| Hover | #262931 | #F4F5FF at 6 % |
| Text, secondary text | #ECEDEF, #A3A7B1 | #F4F5FF, #B8BFEA |
| Selection: surface, text | #1A2FBF, #F4F5FF | #F4F5FF, #1A2FBF |
| Mute on: surface, text | #ECEDEF, #16171B | #F4F5FF, #1A2FBF |
| Solo on: surface, text | #FFD23F, #16171B | #FFD23F, #0F1C78 |
| Record on: surface, symbol | #D92D24, #F4F5FF | #F4F5FF, #D92D24 |
| Arm, clipping, invalid input | #FF5A4E | #FF5A4E |
| Meter: low, high, off | #5CE08A, #FFD23F, #2C2F37 | #F4F5FF, #FFD23F, #F4F5FF at 16 % |
| Message: surface, text, marker | #ECEDEF, #16171B, #D92D24 | #F4F5FF, #1A2FBF, #D92D24 |
| Text on clips | #0B0B0B | #0B0B0B |

Console departs from Direction: every surface is the owner's blue #1A2FBF instead of a neutral
tone. Structure comes from tinted white lines, and the selection is white instead of a second
accent colour. Record on is white with a red symbol, because a red fill on the blue reaches only
2:1. Its lowest contrasts are 4.7:1 for secondary text on a hovered row and 3.1:1 for the arm
outline, which as an outline needs 3:1.

### Patterns to avoid

- A typeface used because it is the default rather than chosen (Inter is the common case), or
  typefaces mixed beyond the text typeface and the value typeface.
- Gradients of any kind, especially purple to blue, and gradient text.
- Glow, neon, drop shadows for depth, frosted glass and blur.
- Skeuomorphic 3D knobs, glossy highlights, fake metal or wood.
- The same large corner radius on everything. Corners are square or slightly rounded, consistent
  per element type.
- Cards and frames around every group.
- Emoji as icons, mixed icon styles. Icons come from one set with one stroke width, and appear
  only where a symbol is clearer than a word.
- The next default. Avoiding one default tends to land on the next: the warm editorial look
  (cream background, high-contrast serif, terracotta accent), neon cyan on near-black (common in
  audio software), or a typeface that generated designs keep choosing (Anthropic's frontend design
  guidance names Space Grotesk). Such a choice needs a reason that wouldn't fit any other product.
- Monospace or uppercase as a "technical" look. Monospace is for values, where equal widths have a
  function. Uppercase with letter-spacing only for short control labels and group labels, never
  for running text.
- Pure #000000 and #FFFFFF without a reason. Text and surfaces use slightly tinted tones. A theme
  that uses pure values has its reason in the document that describes it or in its commit.
- Everything centred. Text is left-aligned, numbers in columns right-aligned; only short single
  lines are centred.
- The same spacing everywhere. Spacing comes from a fixed scale, and the more separate two groups
  are, the more space lies between them.
- Decorative fillers: an icon in a circle above each heading, an accent bar under or next to
  headings, a coloured line along the left edge of a panel.
- Decorative motion: fade-ins, pulsing, bouncing. Motion shows a change of state and lasts at
  most 150 ms. Every transition between states uses a named curve and a duration step from the
  theme, never linear movement or a library's default easing. Motion that follows time or level,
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
