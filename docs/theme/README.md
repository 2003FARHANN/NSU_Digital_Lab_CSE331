# LabMate website theme

The look of the NSU LabMate dashboard, as a theme you can use on any website.

| File | What it is |
|---|---|
| `labmate-theme.css` | the whole theme: colours, fonts, panels, buttons, tables, OLED replica, timeline, project card |
| `fonts/` | Chakra Petch and Share Tech Mono (SIL Open Font License, free to use) |
| `example-card.html` | a ready project card to paste into a portfolio page |
| `../index.html` | the full project website built with this theme |

## Add it to your website

1. Copy the `theme/` folder into your website.
2. In the page `<head>`: `<link rel="stylesheet" href="theme/labmate-theme.css">`
3. Wrap the part you want themed in `<div class="lm-theme"> … </div>`
   (or put `class="lm-theme lm-page"` on `<body>` for a full page).

Everything is scoped to `.lm-theme`, so the rest of your site keeps its own style.

## Building blocks

| Class | Use |
|---|---|
| `lm-wrap` | centred content column (max 1160 px) |
| `lm-section`, `lm-section-head` | page sections with a divider |
| `lm-display`, `lm-h2`, `lm-h3`, `lm-lead`, `lm-muted`, `lm-mono` | type |
| `lm-panel`, `lm-panel--accent` | cut-corner panel with HUD brackets |
| `lm-grid` (set `--lm-min`) | responsive card grid |
| `lm-btn`, `lm-btn--primary` | raised buttons that press in |
| `lm-tag`, `lm-tags`, `lm-stat`, `lm-dot` | small labels, numbers, status light |
| `lm-oled` + `lm-oled-screen` | replica of the 0.96" OLED |
| `lm-table`, `lm-code` | tables and code blocks |
| `lm-figure`, `lm-figure--light` | images with captions (light frame for diagrams) |
| `lm-seq` | numbered steps (for real sequences) |
| `lm-timeline` (+ `lm-now` on the last item) | build history |
| `lm-card` | project card for a portfolio |

## Colours

| Token | Hex | Meaning in the project |
|---|---|---|
| `--lm-void` | `#0b0a16` | background |
| `--lm-cyan` | `#26f0ff` | main accent, links, readouts |
| `--lm-mint` | `#39ff9f` | OK / secured |
| `--lm-yellow` | `#fcee0a` | labels, focus ring |
| `--lm-magenta` | `#ff2a6d` | alarm, corner brackets |
| `--lm-violet` | `#9d6bff` | history, secondary glow |

## Publish the project website on GitHub Pages

Repository → **Settings → Pages** → *Source*: **Deploy from a branch**, *Branch*: `main`, folder **`/docs`** → Save.
After a minute the site is at `https://YOUR-GITHUB-NAME.github.io/NSU-LabMate/`.
