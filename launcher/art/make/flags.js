// Draws launcher/art/flags.png: every country's flag in its place of a grid, the first letter of its code down, the second across.
//   node flags.js <the svg folder of https://github.com/hampusborgos/country-flags> <where the png goes>      (needs Playwright)
// The flags are in the public domain. The launcher's picture is this one with 256 colours.
const fs = require("fs"), path = require("path"), { chromium } = require("playwright");
const [from, to] = process.argv.slice(2), W = 48, H = 32, OWN_SHAPE = ["ch", "va", "np"];

(async () => {
  let page = `<style>body { margin: 0 }
    div { position: absolute; width: ${W}px; height: ${H}px; display: flex; justify-content: center }
    img { width: ${W}px; height: ${H}px; outline: 1.5px solid #1a120a; outline-offset: -1.5px; border-radius: 4px }
    img.own { width: auto }</style>`;
  for (const file of fs.readdirSync(from).filter((f) => /^[a-z]{2}\.svg$/.test(f))) {
    const code = file.slice(0, 2), [down, across] = [...code].map((c) => c.charCodeAt(0) - 97);
    const svg = fs.readFileSync(path.join(from, file)).toString("base64");
    page += `<div style="left: ${across * W}px; top: ${down * H}px"><img class="${OWN_SHAPE.includes(code) ? "own" : ""}" src="data:image/svg+xml;base64,${svg}"></div>`;
  }
  const browser = await chromium.launch(), tab = await browser.newPage({ viewport: { width: 26 * W, height: 26 * H } });
  await tab.setContent(page);
  await tab.screenshot({ path: to, omitBackground: true });
  await browser.close();
})();
