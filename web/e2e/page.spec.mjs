import { test, expect } from '@playwright/test';

const region = (page, name) => page.getByRole('region', { name, exact: true });
const pick = (page, name) => page.getByRole('group', { name: 'Examples' }).getByRole('button', { name, exact: true });

async function forceVerdana(page) {
  await page.addStyleTag({ content: '*, *::before, *::after { font-family: Verdana, sans-serif !important; }' });
}

async function noSidewaysOverflow(page) {
  const sizes = await page.evaluate(() => ({ doc: document.documentElement.scrollWidth, body: document.body.scrollWidth, view: window.innerWidth }));
  expect(sizes.doc).toBeLessThanOrEqual(sizes.view);
  expect(sizes.body).toBeLessThanOrEqual(sizes.view);
}

test('header names the shell and links to the repository', async ({ page }) => {
  await page.goto('/');
  await expect(page.getByRole('heading', { level: 1, name: 'tinderbox' })).toBeVisible();
  await expect(page.getByRole('link', { name: 'Source on GitHub' })).toHaveAttribute('href', 'https://github.com/VideoGameOutlaw/tinderbox');
  await expect(page.getByRole('group', { name: 'Examples' }).getByRole('button')).toHaveCount(8);
});

test('IFS example: tokens, tree, expansion and output agree with the recorded run', async ({ page }) => {
  await page.goto('/');
  await pick(page, 'IFS splitting').click();
  await expect(pick(page, 'IFS splitting')).toHaveAttribute('aria-pressed', 'true');
  await expect(region(page, 'Script')).toContainText('IFS=:');
  await expect(region(page, 'Output')).toContainText('unquoted gives 3 fields');
  await expect(region(page, 'Output')).toContainText('[two][spaces][  two   spaces  ]');
  await expect(region(page, 'Output')).toContainText('exit status 0');

  const tokens = region(page, 'Tokens');
  await expect(tokens.getByRole('listitem', { name: 'word $path' })).toBeVisible();
  await expect(tokens.getByRole('listitem', { name: 'word set' }).first()).toBeVisible();

  const table = region(page, 'Expansion').getByRole('table', { name: 'Word expansion steps' });
  for (const col of ['Word', 'Expanded', 'Fields', 'Final']) await expect(table.getByRole('columnheader', { name: col })).toBeVisible();
  // `set -- $path` with IFS=: splits one expanded string into three fields.
  const row = table.getByRole('row').filter({ has: page.getByRole('rowheader', { name: '$path', exact: true }) }).first();
  await expect(row.getByRole('cell').nth(0)).toHaveText('usr:local:bin');
  await expect(row.getByRole('cell').nth(1).locator('.field')).toHaveText(['usr', 'local', 'bin']);
  // The quoted form stays one field.
  const quoted = table.getByRole('row').filter({ has: page.getByRole('rowheader', { name: '"$path"', exact: true }) }).first();
  await expect(quoted.getByRole('cell').nth(2).locator('.field')).toHaveText(['usr:local:bin']);

  await expect(region(page, 'Parse tree')).toContainText('set -- $path');
});

test('picking another example replaces every panel', async ({ page }) => {
  await page.goto('/');
  await pick(page, 'IFS splitting').click();
  await expect(region(page, 'Tokens').getByRole('listitem', { name: 'word $path' })).toBeVisible();
  await pick(page, 'Pipeline and 2>&1').click();
  await expect(region(page, 'Script')).toContainText('sort > fruit.txt');
  await expect(region(page, 'Script')).not.toContainText('IFS=:');
  await expect(region(page, 'Tokens').getByRole('listitem', { name: 'word $path' })).toHaveCount(0);
  await expect(region(page, 'Tokens').getByRole('listitem', { name: 'operator |' }).first()).toBeVisible();
  await expect(region(page, 'Tokens').getByRole('listitem', { name: 'IO number 2' }).first()).toBeVisible();
  await expect(region(page, 'Output')).toContainText('apple\nmango\nzebra');

  const tree = region(page, 'Parse tree');
  const pipeline = tree.getByRole('button', { name: 'pipeline', exact: true });
  await expect(pipeline).toHaveAttribute('aria-expanded', 'true');
  await expect(tree.getByRole('button', { name: 'stage 1: group' })).toBeVisible();
  await pipeline.click();
  await expect(pipeline).toHaveAttribute('aria-expanded', 'false');
  await expect(tree.getByRole('button', { name: 'stage 1: group' })).toBeHidden();

  const events = region(page, 'Timeline').getByRole('list', { name: 'Process events' });
  await expect(events.getByRole('listitem').filter({ hasText: /^.*pipe: read fd \d+, write fd \d+/ })).toHaveCount(1);
  await expect(events.getByRole('listitem').filter({ hasText: 'redirect fd 2 >& 1' })).toHaveCount(1);
  await expect(events.getByRole('listitem').filter({ hasText: 'redirect fd 1 > fruit.txt' })).toHaveCount(1);
  await expect(events.getByRole('listitem').filter({ hasText: /exec \S*\/sort: sort/ })).toHaveCount(1);
});

test('timeline steps through fork, exec and wait events', async ({ page }) => {
  await page.goto('/');
  await pick(page, 'Here-documents').click();
  const tl = region(page, 'Timeline');
  const status = tl.getByRole('status');
  const total = await tl.getByRole('list', { name: 'Process events' }).getByRole('listitem').count();
  expect(total).toBeGreaterThan(5);
  await expect(status).toHaveText(new RegExp(`^Event 1 of ${total}: `));
  await expect(tl.getByRole('button', { name: 'Previous event' })).toBeDisabled();
  await tl.getByRole('button', { name: 'Next event' }).click();
  await expect(status).toHaveText(new RegExp(`^Event 2 of ${total}: `));
  await expect(tl.getByRole('slider', { name: 'Timeline step' })).toHaveValue('1');
  await tl.getByRole('slider', { name: 'Timeline step' }).fill(String(total - 1));
  await expect(status).toHaveText(new RegExp(`^Event ${total} of ${total}: shell exit status 0`));
  await expect(tl.getByRole('button', { name: 'Next event' })).toBeDisabled();
  // The here-document reaches cat as a redirection of fd 0.
  await expect(tl.getByRole('listitem').filter({ hasText: /redirect fd 0 <<-? here-document/ })).toHaveCount(3);
  await expect(region(page, 'Parse tree').getByLabel('here-document body for EOT').first()).toContainText('struck $name');
});

test('command substitution children are lanes of their own', async ({ page }) => {
  await page.goto('/#5-substitution-arith');
  await expect(pick(page, 'Nested $( ) and $(( ))')).toHaveAttribute('aria-pressed', 'true');
  const events = region(page, 'Timeline').getByRole('list', { name: 'Process events' });
  await expect(events.getByRole('listitem').filter({ hasText: /wait for child \d+: status 0 \(command substitution\)/ })).toHaveCount(3);
  const table = region(page, 'Expansion').getByRole('table');
  const row = table.getByRole('row').filter({ has: page.getByRole('rowheader', { name: '"square of $n is $((n * n))"', exact: true }) }).first();
  await expect(row.getByRole('cell').nth(2)).toHaveText('square of 4 is 16');
});

for (const width of [375, 1024]) {
  test(`no sideways overflow at ${width}px with Verdana`, async ({ page }) => {
    await page.setViewportSize({ width, height: 900 });
    await page.goto('/');
    await forceVerdana(page);
    const buttons = page.getByRole('group', { name: 'Examples' }).getByRole('button');
    const n = await buttons.count();
    for (let i = 0; i < n; i++) {
      await buttons.nth(i).click();
      await expect(region(page, 'Timeline').getByRole('listitem').first()).toBeVisible();
      await expect(region(page, 'Tokens').getByRole('listitem').first()).toBeVisible();
      await noSidewaysOverflow(page);
    }
    // Each panel draws something in view.
    for (const name of ['Script', 'Output', 'Tokens', 'Parse tree', 'Expansion', 'Timeline']) {
      const box = await region(page, name).boundingBox();
      expect(box.width).toBeGreaterThan(200);
      expect(box.x + box.width).toBeLessThanOrEqual(width);
    }
  });
}
