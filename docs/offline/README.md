# Build the offline manual

The [user manual](../manual/README.md) is written in Markdown. This optional publishing tool assembles the chapters, first design lesson, Orion study, verification record and transcript into one HTML file. The desktop application and solver have no Node.js dependency.

From the repository root, use Node.js 20 or later and npm.

```sh
npm ci --prefix docs/offline --ignore-scripts
npm run --prefix docs/offline build
```

Open `release/LinacLab-Manual.html` locally. The first command fetches the locked documentation tools. Rendering then works offline. Marked converts trusted repository Markdown to HTML. KaTeX produces native MathML. The file includes images and a local section search. Source, dataset and video links can open GitHub.

When editing, keep the list of chapters in [build.mjs](build.mjs) synchronized with the [manual index](../manual/README.md). The build checks for missing local files and chapter anchors. Verify the screenshots and numeric examples against the current executable. Test the reader in a narrow window, search for a field, follow the link, switch themes and preview print output. Only run the renderer on reviewed sources.
