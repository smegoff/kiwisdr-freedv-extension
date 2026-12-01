// Opt-in: opens a real receiver channel. Run only in an approved idle window.
// npm dependency: playwright. Supply KIWI_TEST_URL and an installed Chromium.
const { chromium } = require('playwright');
const assert = require('node:assert/strict');
(async () => {
  const url = new URL(process.env.KIWI_TEST_URL);
  url.searchParams.set('ext', 'FreeDV');
  const browser = await chromium.launch({executablePath:process.env.CHROME_PATH,
    args:['--autoplay-policy=no-user-gesture-required']});
  try {
    const page = await browser.newPage();
    await page.goto(url.href, {waitUntil:'domcontentloaded',timeout:90000});
    await page.waitForFunction(() => typeof freedv !== 'undefined' &&
      w3_el('id-freedv-test') && !freedv.running, null, {timeout:60000});
    for (const mode of ['700D','RADEV2']) {
      await page.evaluate(m => {
        if (!freedv.modes.includes(m) || !freedv_test_available_for_mode(m))
          throw new Error('reference mode unavailable: '+m);
        if (freedv.reporter_opt_in) throw new Error('Reporter must remain off');
        freedv_mode_cb('freedv.mode',freedv.modes.indexOf(m),false);
        w3_el('id-freedv-test').click();
      }, mode);
      await page.waitForFunction(() => freedv.testing, null, {timeout:5000});
      await page.waitForFunction(() => !freedv.testing && !!freedv.last_test_result,
        null,{timeout:90000});
      const result = await page.evaluate(() => ({result:freedv.last_test_result,
        error:w3_el('id-freedv-error').textContent}));
      console.log(mode, JSON.stringify(result));
      assert.equal(result.result,'test passed');
    }
    if (process.env.KIWI_TEST_HOLD_SECONDS) {
      const seconds = Number(process.env.KIWI_TEST_HOLD_SECONDS);
      assert.ok(Number.isInteger(seconds) && seconds > 0 && seconds <= 900);
      await page.evaluate(() => w3_el('id-freedv-start').click());
      await page.waitForFunction(() => w3_el('id-freedv-state').textContent === 'running',
        null,{timeout:20000});
      console.log('active soak started');
      await page.waitForTimeout(seconds * 1000);
      await page.evaluate(() => w3_el('id-freedv-start').click());
    }
  } finally { await browser.close(); }
})().catch(err => { console.error(err.message); process.exitCode = 1; });
