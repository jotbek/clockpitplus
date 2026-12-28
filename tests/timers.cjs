// Real browser against a disposable simulator. Closing the page must not
// stop the device's countdown. No GPIO or user settings are touched.
'use strict';
const {chromium}=require('playwright');
const assert=require('node:assert/strict');

async function test(){
  const port=Number(process.env.CLOCKPIT_TEST_PORT||8080);
  assert(Number.isInteger(port)&&port>0&&port<65536);
  const host='http://127.0.0.1:'+port;
  const browser=await chromium.launch({channel:process.env.CLOCKPIT_TEST_CHANNEL||undefined});
  const context=await browser.newContext({viewport:{width:390,height:820},isMobile:true,hasTouch:true});
  const status=async()=>await (await context.request.get(host+'/api/state')).json();
  const errors=[];
  let simulator=false;
  try {
    assert.equal((await status()).stats.driver,'Simulator');
    simulator=true;
    const page=await context.newPage();
    page.on('pageerror',err=>errors.push(err.message));
    page.setDefaultTimeout(15000);
    await page.goto(host);
    await page.waitForFunction(()=>online);
    assert(await page.evaluate(()=>send({id:'clock',auto_effect:0,effect_overrides:{},
      brightness:255,speed:1,slideshow:0,clock:{face:'horizon',opacity:100}})));
    const open=()=>page.locator('#autoEffect').click();
    const apply=async()=>{
      await page.locator('#timerApply').click();
      await page.locator('#modal').waitFor({state:'hidden'});
    };
    for(const [language,width] of [['en',390],['pl',320]]){
      if(await page.locator('html').getAttribute('lang')!==language)await page.locator('#language').click();
      await page.setViewportSize({width,height:820});
      await open();
      assert.equal(await page.locator('#timerDefault').getAttribute('aria-pressed'),'true');
      for(const value of ['4','3601','5.1','0','']){
        await page.locator('#timerSeconds').fill(value);
        assert(await page.locator('#timerApply').isDisabled());
      }
      await page.locator('[data-seconds="30"]').click();
      assert(await page.locator('#timerApply').isEnabled());
      await apply();
      assert.equal((await status()).auto_effect,30);
      await open();
      await page.locator('#timerScene').click();
      await page.locator('[data-seconds="15"]').click();
      if(process.env.CLOCKPIT_SHOTS)await page.locator('#modal').screenshot({path:'build/timer-'+width+'.png'});
      assert(await page.evaluate(()=>{
        const m=document.getElementById('modal');
        return m.scrollWidth<=m.clientWidth+1&&document.documentElement.scrollWidth===window.innerWidth;
      }),'timer fits '+width);
      await page.locator('[data-seconds="0"]').click();
      await apply();
      assert.deepEqual((await status()).effect_overrides,{clock:0});
      assert(await page.locator('#autoCountdown').isHidden());
      await open();
      assert.equal(await page.locator('#timerScene').getAttribute('aria-pressed'),'true');
      await page.locator('#timerInherit').click();
      await apply();
      assert.deepEqual((await status()).effect_overrides,{});
      await page.locator('#autoCountdown').waitFor();
      await page.locator('#pause').click();await page.waitForFunction(()=>state.paused);
      const frozen=(await status()).auto_remaining_ms;
      await page.waitForTimeout(300);
      assert(Math.abs((await status()).auto_remaining_ms-frozen)<50);
      await page.locator('#pause').click();await page.waitForFunction(()=>!state.paused);
    }
    await open();await page.locator('#timerScene').click();
    await page.locator('#timerSeconds').fill('5');await apply();
    assert(await page.evaluate(()=>{
      const backup=settingsData(state);
      const saved=validTimers(backup)&&backup.effect_overrides.clock===5&&backup.auto_effect===30;
      delete backup.auto_effect;delete backup.effect_overrides;
      return saved&&validTimers(backup)&&!validTimers({auto_effect:3})&&!validTimers({effect_overrides:{missing:30}});
    }));
    assert.equal((await status()).effect_remaining_ms,0);
    await page.close();
    const start=Date.now();
    let result=null;
    while(Date.now()-start<8500){
      result=await status();
      if(result.effect_remaining_ms>0)break;
      await new Promise(resolve=>setTimeout(resolve,100));
    }
    assert(result.effect_remaining_ms>0&&result.auto_remaining_ms>3300,'clock acts with browser closed');
    assert.deepEqual(errors,[]);
    console.log('PASS  timers, validation, per-scene opt-out, inheritance, pause and automatic playback with page closed');
  }finally{
    if(simulator)await context.request.post(host+'/api/set',{headers:{Origin:host},data:{auto_effect:0,effect_overrides:{},id:'clock'}}).catch(()=>{});
    await browser.close();
  }
}
test().catch(error=>{console.error(error);process.exitCode=1});
