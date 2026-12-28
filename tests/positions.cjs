// Use a disposable simulator. Two controllers edit the same device, including
// a scene change between opening the dialog and applying the draft.
'use strict';
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const fs=require('node:fs/promises');

async function test(){
  const port=Number(process.env.CLOCKPIT_TEST_PORT||8080);
  assert(Number.isInteger(port)&&port>0&&port<65536);
  const host='http://127.0.0.1:'+port;
  const browser=await chromium.launch({channel:process.env.CLOCKPIT_TEST_CHANNEL||undefined});
  try{
    const phone=await browser.newPage({viewport:{width:390,height:844},isMobile:true,hasTouch:true});
    const desktop=await browser.newPage();
    const status=async()=>await (await phone.request.get(host+'/api/state')).json();
    assert.equal((await status()).stats.driver,'Simulator');
    const errors=[];
    for(const page of [phone,desktop]){
      page.setDefaultTimeout(12000);
      page.on('pageerror',error=>errors.push(error.message));
      await page.goto(host);
      await page.waitForFunction(()=>online);
    }
    const move=async(data,page=phone)=>assert(await page.evaluate(data=>send(data),data));
    const click=selector=>phone.locator(selector).click();
    const modal=phone.locator('#modal');
    const apply=async()=>{
      await click('.clockFooter .primary');
      await modal.waitFor({state:'hidden'});
    };
    const anchor=i=>phone.locator('.anchorPoint').nth(i).tap();
    const preview=()=>phone.waitForFunction(()=>{
      const box=document.querySelector('.clockBounds');
      return box.style.width&&!box.hidden&&document.querySelector('.clockIssue').hidden;
    });
    const time={layout:'inline',x:100,y:0};
    const date={auto:false,x:0,y:100},weather={auto:true,x:100,y:0};
    await move({id:'koi',paused:true,overlay:true,slideshow:0,positions:{},weather_location:null,
      clock:{...time,size:1},details:{date:{...date,enabled:true},weather:{...weather,face:false,enabled:false}}});
    await click('#editClock');
    assert.equal(await phone.locator('.placementScope strong').textContent(),await phone.evaluate(()=>nameOf(current())));
    assert(await phone.locator('#defaultPosition').isDisabled());
    await anchor(0);
    await click('[data-layer=date]');await anchor(8);
    await click('[data-layer=weather]');await anchor(3);
    const local={time:{layout:'inline',x:0,y:0},date:{auto:false,x:100,y:100},weather:{auto:false,x:0,y:50}};
    assert.deepEqual((await status()).positions,{},'edits are still drafts');
    // Both the preview and the save target remain on Koi after navigation.
    await move({id:'tunnel',paused:true,clock:{layout:'stacked',x:50,y:50}},desktop);
    await phone.waitForFunction(()=>state.id==='tunnel');
    await click('[data-layer=time]');
    await preview();
    assert.equal(await phone.locator('.placementScope strong').textContent(),
      await phone.evaluate(()=>nameOf(byId('koi'))));
    await apply();
    let s=await status();
    assert.equal(s.id,'tunnel');assert(s.paused);
    assert.equal(s.clock.layout,'stacked');
    assert.deepEqual(s.positions.koi,local);
    assert.deepEqual(s.position_defaults,{time,date,weather});
    await move({id:'koi',paused:true});
    await phone.reload();
    await phone.waitForFunction(()=>online&&state.id==='koi');
    await click('#editClock');
    assert.equal(await phone.locator('.anchorPoint').nth(0).getAttribute('aria-pressed'),'true');
    for(const [language,width] of [['en',390],['pl',320]]){
      await click('#close');
      if(await phone.locator('html').getAttribute('lang')!==language)await click('#language');
      await phone.setViewportSize({width,height:width===320?603:844});
      await click('#editClock');
      await preview();
      if(process.env.CLOCKPIT_SHOTS)await modal.screenshot({path:'build/placement-'+width+'.png'});
      for(const field of ['time','date','weather']){
        await click('[data-layer='+field+']');
        assert(await modal.evaluate(e=>e.scrollWidth<=e.clientWidth+1&&
          document.documentElement.scrollWidth===window.innerWidth),'dialog fits '+width);
        assert(await phone.locator('#defaultPosition').isEnabled());
      }
    }
    await click('#defaultPosition');await click('#close');
    assert.deepEqual((await status()).positions.koi,local,'cancel leaves placement intact');
    await click('#editDetails');await click('#defaultPosition');
    await move({position_module:'koi',clock:{x:50},details:{date:{opacity:65}}},desktop);
    await apply();
    s=await status();
    assert.deepEqual(s.positions.koi,{time:{...local.time,x:50},date:local.date});
    assert.equal(s.details.date.opacity,65,'another controller can change a different field');
    assert(s.details.weather.auto);
    // Export while a customized module is selected, then restore on another.
    const download=phone.waitForEvent('download');
    await phone.evaluate(()=>document.getElementById('backup').click());
    const file=await (await download).path();
    const backup=JSON.parse(await fs.readFile(file,'utf8'));
    assert.deepEqual(backup.settings.positions,s.positions);
    assert.equal(backup.settings.clock.x,time.x);
    assert.equal(backup.settings.details.date.x,date.x);
    assert(!('weather_location' in backup.settings));
    assert(await phone.evaluate(data=>{
      const saved=sceneData(state);
      if(saved.clock.x!==50||saved.details.date.x!==100||saved.positions||!validBackup(data))return false;
      data.settings.positions.koi.time.x=101;
      if(validBackup(data))return false;
      delete data.settings.positions;
      return validBackup(data)&&Object.keys(settingsData(data.settings).positions).length===0;
    },backup));
    await move({id:'rainbow',positions:{},clock:{x:10}});
    await phone.locator('#configFile').setInputFiles(file);
    await click('#modal .primary');
    await phone.waitForFunction(()=>state.id==='koi');
    const restored=await status();
    assert.deepEqual(restored.positions,s.positions);
    assert.deepEqual(restored.position_defaults,s.position_defaults);
    assert.deepEqual(restored.clock,s.clock);assert.deepEqual(restored.details,s.details);
    await move({id:'rainbow'});
    assert.equal((await status()).clock.x,100);
    assert.deepEqual(errors,[]);
    console.log('PASS  module placements, two controllers, draft targeting, inheritance, backups and phone layouts');
  }finally{await browser.close()}
}
test().catch(error=>{console.error(error);process.exitCode=1});
