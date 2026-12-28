// Run on a disposable simulator. Count distinct frames painted by the
// phone panel, including fallback after an invalid batch and a delayed reply.
'use strict';
const {chromium}=require('playwright');
const assert=require('node:assert/strict');

async function test(){
  const port=Number(process.env.CLOCKPIT_TEST_PORT||8080);
  assert(Number.isInteger(port)&&port>0&&port<65536);
  const host='http://127.0.0.1:'+port;
  const browser=await chromium.launch({channel:process.env.CLOCKPIT_TEST_CHANNEL||undefined});
  try {
    const page=await browser.newPage({viewport:{width:390,height:850},isMobile:true,hasTouch:true});
    const initial=await (await page.request.get(host+'/api/state')).json();
    assert.equal(initial.stats.driver,'Simulator');
    assert.equal(initial.preview_hz,25);
    const errors=[];
    page.on('pageerror',err=>errors.push(err.message));
    page.setDefaultTimeout(12000);
    // Batch both genuine visibility changes into a single observer delivery.
    // A busy browser can queue hide and show before running the callback.
    await page.addInitScript(()=>{
      const Observer=window.IntersectionObserver;
      window.IntersectionObserver=class extends Observer{
        constructor(run,options){
          super((entries,observer)=>{
            if(window.deferredVisibility && entries[0].target.id==='stage'){
              window.deferredVisibility.push(...entries);
              window.releaseVisibility=()=>{
                const records=window.deferredVisibility;
                window.deferredVisibility=null;
                run(records,observer);
              };
            }else run(entries,observer);
          },options);
        }
      };
    });
    await page.goto(host);
    await page.waitForFunction(()=>online&&visible&&frame);
    assert(await page.evaluate(()=>send({id:'solar',paused:false,brightness:255,rotation:0,
      speed:1,slideshow:0,overlay:false,auto_effect:0,effect_overrides:{}})));
    await page.evaluate(()=>{
      window.paints=[];
      const original=paint;
      paint=function(){
        if(frame && window.previousFrame!==frame){
          window.paints.push(performance.now());
          window.previousFrame=frame;
        }
        original();
      };
    });
    const mode=async value=>{
      await page.locator('#feed').click();
      await page.locator('#modal button').filter({hasText:value}).click();
      await page.locator('#modal').waitFor({state:'hidden'});
    };
    const measure=async ms=>{
      await page.waitForTimeout(450);
      await page.evaluate(()=>{window.paints=[];performance.clearResourceTimings()});
      await page.waitForTimeout(ms);
      return page.evaluate(()=>{
        const calls=performance.getEntriesByType('resource').filter(a=>/\/api\/(preview|frame)/.test(a.name));
        return {count:paints.length,requests:calls.length,mode:preview,
          fps:(paints.length-1)*1000/(paints.at(-1)-paints[0]),
          raw:calls.reduce((n,a)=>n+a.decodedBodySize,0),wire:calls.reduce((n,a)=>n+a.transferSize,0)};
      });
    };
    await mode('Live');
    const live=await measure(3600);
    assert.equal(live.mode,'live');
    assert(live.fps>14 && live.fps<29 && live.requests<live.count*.65,JSON.stringify(live));
    assert(live.raw>live.wire && live.wire>0,'compressed live preview');
    await mode('Lite');
    const lite=await measure(2400);
    assert.equal(lite.mode,'lite');
    assert(lite.fps>2&&lite.fps<8,JSON.stringify(lite));
    await mode('Eco');
    const eco=await measure(2300);
    assert.equal(eco.mode,'eco');
    assert(eco.count>=1&&eco.count<=2,JSON.stringify(eco));
    await mode('Preview off');
    assert(await page.evaluate(()=>frame===null && !pendingFrames.length && !feedRequest));
    let release,started;
    const block=new Promise(resolve=>release=resolve);
    const intercepted=new Promise(resolve=>started=resolve);
    await page.route('**/api/preview?*',async route=>{
      started();
      await block;
      await route.continue().catch(()=>{});
    },{times:1});
    await mode('Live');
    await Promise.race([intercepted,page.waitForTimeout(3000).then(()=>{throw Error('Missing request')})]);
    await mode('Preview off');
    release();
    const off=await measure(400);
    assert.equal(off.count,0);
    assert.equal(off.requests,0);
    assert(await page.evaluate(()=>!frame&&!pendingFrames.length),'late reply did not repaint');
    await page.route('**/api/preview?*',route=>route.fulfill({
      status:200,body:'bad',headers:{'X-Preview-Sequence':'1'}
    }),{times:1});
    await mode('Live');
    await page.waitForFunction(()=>retryBatches>performance.now()&&frame?.length===12288);
    assert(await page.evaluate(()=>send({paused:true})));
    const paused=await measure(1600);
    assert(paused.count<=2 && paused.requests<=2,'paused frame rate');
    assert(await page.evaluate(()=>send({paused:false})));
    await mode('Live');
    await page.waitForFunction(()=>feedCursor!=='0');
    await page.evaluate(()=>go('telemetry'));
    assert(await page.evaluate(()=>!pendingFrames.length&&!feedRequest));
    await page.evaluate(()=>go('home'));
    await page.waitForFunction(()=>feedCursor!=='0'&&visible);
    await page.evaluate(()=>{window.deferredVisibility=[];go('telemetry')});
    await page.waitForFunction(()=>window.deferredVisibility.some(e=>!e.isIntersecting));
    await page.evaluate(()=>go('home'));
    await page.waitForFunction(()=>window.deferredVisibility.at(-1)?.isIntersecting===true);
    assert(await page.evaluate(()=>{window.releaseVisibility();return visible}),'resume with the last visibility record');
    await page.waitForFunction(()=>feedCursor!=='0'&&visible&&!$('home').hidden);
    assert.deepEqual(errors,[]);
    console.log('PASS  Live',live.fps.toFixed(2),'FPS, Lite',lite.fps.toFixed(2),
      'FPS, Eco, Off, cancellation, fallback and resume');
  }finally{await browser.close()}
}
test().catch(error=>{console.error(error);process.exitCode=1});
