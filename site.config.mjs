/**
 * The docs site of topdo, built by research-kit's site-kit.
 * From research-kit/ts/site-kit:
 *
 *     KIT_CONFIG=~/Documents/topdo/site.config.mjs pnpm run preview
 */

export default {
  title: 'topdo',
  subtitle: 'A todo list for the KDE Plasma top bar',
  // The Cloudflare Worker `pnpm run deploy` deploys to.
  worker: 'topdo-docs',
  docsDir: 'docs',
  // The glossary doc, relative to docsDir: the first use of each term links to its entry.
  glossary: 'glossary.md',
};
