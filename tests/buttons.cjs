// Run against an isolated simulator. Exercise each visible button through the
// same control path a phone uses, including pause, replay and module changes.
'use strict';
const {chromium}=require('playwright');
const assert=require('node:assert/strict');

async function test(){
  const port=Number(process.env.CLOCKPIT_TEST_PORT||8080);
  assert(Number.isInteger(port)&&port>0&&port<65536);
  const host='http://127.0.0.1:'+port;
  const browser=await chromium.launch({channel:process.env.CLOCKPIT_TEST_CHANNEL||undefined});
  try {
    const context=await browser.newContext({viewport:{width:320,height:820},isMobile:true,hasTouch:true});
    const status=async()=>await (await context.request.get(host+'/api/state')).json();
    const initial=await status();
    assert.equal(initial.stats.driver,'Simulator');
    const page=await context.newPage(),errors=[];
    page.on('pageerror',err=>errors.push(err.message));
    page.setDefaultTimeout(15000);
    await page.goto(host);
    await page.locator('#connected').filter({hasText:'Online'}).waitFor({state:'attached'});
    const effect=page.locator('#effect');
    for(const [language,width] of [['en',320],['pl',390]]){
      if(await page.locator('html').getAttribute('lang')!==language)await page.locator('#language').click();
      await page.setViewportSize({width,height:820});
      for(const module of initial.modules){
        assert(await page.evaluate(id=>send({id,brightness:255,overlay:false,speed:1,slideshow:0}),module.id));
        assert.equal(await effect.locator('span').textContent(),module.effect[language]);
        assert(await effect.isVisible() && await effect.isEnabled());
        const [response]=await Promise.all([
          page.waitForResponse(r=>r.url().endsWith('/api/set')&&r.request().method()==='POST'),
          effect.click()
        ]);
        assert.equal(response.request().postDataJSON().action,module.action);
        const snapshot=await response.json();
        assert.equal(snapshot.id,module.id);
        assert(snapshot.effect_remaining_ms>0&&snapshot.effect_remaining_ms<=module.effect.ms);
        await page.locator('#effectTime').waitFor();
        const visits=page.locator('#reefVisits');
        if(module.id==='clockwork'){
          assert(await visits.isVisible());
          for(const name of ['feed','pearl','jellies','turtles']){
            const encounter=visits.locator('[data-visit="'+name+'"]');
            await encounter.tap();
            await encounter.locator('#effectTime').waitFor();
            assert.equal((await status()).aquarium_event,name);
            assert(await encounter.evaluate(b=>b.scrollWidth<=b.clientWidth+1&&b.clientHeight>=44));
          }
          await page.locator('#pause').tap();
          await page.waitForFunction(()=>state.paused);
          assert(await visits.locator('button').first().isDisabled());
          await page.locator('#pause').tap();
          await page.waitForFunction(()=>!state.paused);
          await effect.tap();
          await effect.locator('#effectTime').waitFor();
          assert.equal((await status()).aquarium_event,'shark');
          await page.locator('#autoEffect').click();
          await page.locator('#reefTimer button').nth(language==='en'?1:0).click();
          await page.locator('#timerApply').click();
          await page.waitForFunction(v=>state.aquarium_mix===v,language==='pl');
          await page.locator('#timerApply').waitFor({state:'hidden'});
        }else assert(await visits.isHidden());
        const pond=page.locator('#pondVisits');
        if(module.id==='koi'){
          assert(await pond.isVisible());
          for(const name of ['dragonfly','frog','fry','moonlight']){
            const visit=pond.locator('[data-visit="'+name+'"]');
            await visit.tap();
            await visit.locator('#effectTime').waitFor();
            assert.equal((await status()).pond_event,name);
            assert(await visit.evaluate(b=>b.scrollWidth<=b.clientWidth+1&&b.clientHeight>=44));
          }
          const hint=page.locator('#pondHint');
          await hint.waitFor();
          const area=page.locator('#display');
          await area.scrollIntoViewIfNeeded();
          const box=await area.boundingBox();
          const [drop]=await Promise.all([
            page.waitForRequest(r=>r.url().endsWith('/api/set')&&r.method()==='POST'),
            page.touchscreen.tap(box.x+box.width*.3,box.y+box.height*.7)
          ]);
          assert.deepEqual(drop.postDataJSON(),{action:'feed',bait:[19,44]});
          await effect.locator('#effectTime').waitFor();
          assert.equal((await status()).pond_event,'feed');
          await page.locator('#depth').tap();
          assert(await hint.isHidden());
          await page.locator('#depth').tap();
          await hint.waitFor();
          await page.locator('#pause').tap();
          await page.waitForFunction(()=>state.paused);
          assert(await hint.isHidden()&&await pond.locator('button').first().isDisabled());
          await page.locator('#pause').tap();
          await page.waitForFunction(()=>!state.paused);
        }else assert(await pond.isHidden()&&await page.locator('#pondHint').isHidden());
        const dragon=page.locator('#dragonHint');
        if(module.id==='dragon'){
          await dragon.waitFor();
          const area=page.locator('#display');
          await area.scrollIntoViewIfNeeded();
          const box=await area.boundingBox();
          const [look]=await Promise.all([
            page.waitForRequest(r=>r.url().endsWith('/api/set')&&r.method()==='POST'),
            page.touchscreen.tap(box.x+box.width*.15,box.y+box.height*.85)
          ]);
          assert.deepEqual(look.postDataJSON(),{action:'firebreath',focus:[9,54]});
          await effect.locator('#effectTime').waitFor();
          await page.locator('#depth').tap();
          assert(await dragon.isHidden());
          await page.locator('#depth').tap();
          await dragon.waitFor();
          await page.locator('#pause').tap();
          await page.waitForFunction(()=>state.paused);
          assert(await dragon.isHidden());
          await page.locator('#pause').tap();
          await page.waitForFunction(()=>!state.paused);
        }else assert(await dragon.isHidden());
        assert(await effect.evaluate(b=>document.documentElement.scrollWidth===window.innerWidth&&
          b.scrollWidth<=b.clientWidth+1&&document.getElementById('now').getBoundingClientRect().right<=b.getBoundingClientRect().left+1),
          module.id+' on '+language+' at '+width);
      }
    }
    await effect.click();
    await page.locator('#pause').click();
    await page.waitForFunction(()=>state.paused);
    assert(await effect.isDisabled());
    await page.locator('#pause').click();
    await page.waitForFunction(()=>!state.paused);
    assert(await effect.isEnabled());
    await page.locator('#next').click();
    await page.waitForFunction(()=>state.effect_remaining_ms===0);
    assert(await page.locator('#effectTime').isHidden());
    assert.deepEqual(errors,[]);
    console.log('PASS ',initial.modules.length,'scenes, aquarium and pond visits, tap feeding and dragon focus, both languages, narrow screens and replay');
  }finally{await browser.close()}
}
test().catch(error=>{console.error(error);process.exitCode=1});
