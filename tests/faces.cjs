// Use a disposable simulator. Check the actual previews, saved styles and
// fallback for backups created before the standalone clock had a face picker.
'use strict';
const {chromium}=require('playwright');
const assert=require('node:assert/strict');

async function test(){
  const port=Number(process.env.CLOCKPIT_TEST_PORT||8080);
  assert(Number.isInteger(port)&&port>0&&port<65536);
  const host='http://127.0.0.1:'+port;
  const browser=await chromium.launch({channel:process.env.CLOCKPIT_TEST_CHANNEL||undefined});
  try {
    const page=await browser.newPage({viewport:{width:390,height:820},isMobile:true,hasTouch:true});
    const status=async()=>await (await page.request.get(host+'/api/state')).json();
    assert.equal((await status()).stats.driver,'Simulator');
    const errors=[];
    page.on('pageerror',err=>errors.push(err.message));
    page.setDefaultTimeout(12000);
    await page.goto(host);
    await page.waitForFunction(()=>online);
    for(const [language,width] of [['en',390],['pl',320]]){
      if(await page.locator('html').getAttribute('lang')!==language)await page.locator('#language').click();
      await page.setViewportSize({width,height:820});
      assert(await page.evaluate(()=>send({id:'clock',paused:true,overlay:false,brightness:255,
        clock:{face:'horizon',layout:'auto',font:'pixel',size:0,opacity:100},slideshow:0})));
      await page.locator('#editClock').click();
      await page.waitForFunction(()=>Array.from(document.querySelectorAll('.faceChoice canvas'))
        .filter(c=>c.getContext('2d').getImageData(0,0,64,64).data.some((v,i)=>i%4!==3&&v>50)).length===4);
      const current=page.locator('#currentFace');
      assert(await current.isVisible());
      assert(await page.locator('#overlay').isHidden());
      assert.equal((await page.locator('.faceChoice[aria-pressed=true]').textContent()).trim(),'Horizon');
      if(process.env.CLOCKPIT_SHOTS)await page.locator('#modal').screenshot({path:'build/picker-'+width+'.png'});
      for(const face of ['orbit','metro','classic','horizon']){
        await page.locator('[data-face='+face+']').click();
        assert.equal(await page.locator('.positionGrid').isVisible(),face==='classic');
        assert.equal((await status()).clock.face,'horizon');
        assert(await page.evaluate(()=>{
          const m=document.getElementById('modal');
          return m.scrollWidth<=m.clientWidth+1&&document.documentElement.scrollWidth===window.innerWidth;
        }),'clock picker fits '+width);
      }
      await page.locator('[data-face=orbit]').click();
      await page.locator('#close').click();
      assert.equal((await status()).clock.face,'horizon');
      await page.locator('#editClock').click();
      await page.locator('[data-face=metro]').click();
      await page.locator('.clockFooter .primary').click();
      await page.waitForFunction(()=>!document.getElementById('modal').open&&state.clock.face==='metro');
      assert.equal((await status()).clock.face,'metro');
      assert(await page.evaluate(()=>{
        const saved=settingsData(state);
        const ok=saved.clock.face==='metro'&&validClock(saved.clock);
        delete saved.clock.face;
        return ok&&validClock(saved.clock)&&!validClock({...saved.clock,face:'unknown'});
      }));
      assert(await page.evaluate(()=>send({id:'tunnel'})));
      await page.locator('#editClock').click();
      assert(await page.locator('.faceChoice').count()===0);
      assert(await page.locator('.positionGrid').isVisible());
      await page.locator('.clockFooter .subtle').click();
      await page.locator('.clockFooter .primary').click();
      await page.locator('#modal').waitFor({state:'hidden'});
      assert.equal((await status()).clock.face,'metro');
    }
    assert.deepEqual(errors,[]);
    console.log('PASS  clock faces, thumbnails, draft/cancel/apply, legacy settings and overlays');
  }finally{await browser.close()}
}
test().catch(error=>{console.error(error);process.exitCode=1});
