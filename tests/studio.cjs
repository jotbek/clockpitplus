// Optional smoke test against the local --simulate instance. Use a clean browser context.
// Start 'make simulate' first. Install Playwright and its Chromium browser separately.
'use strict';
const {chromium}=require('playwright');
const assert=require('node:assert/strict');

async function test(){
  const port=Number(process.env.CLOCKPIT_TEST_PORT||8080);
  assert(Number.isInteger(port)&&port>0&&port<65536);
  const host='http://127.0.0.1:'+port;
  const browser=await chromium.launch({channel:process.env.CLOCKPIT_TEST_CHANNEL||undefined});
  try {
    const context=await browser.newContext({viewport:{width:393,height:852},isMobile:true,hasTouch:true});
    await context.route(url=>url.origin!==host,r=>r.abort());
    const page=await context.newPage(),errors=[];
    const state=async()=>await (await context.request.get(host+'/api/state')).json();
    assert.equal((await state()).stats.driver,'Simulator');
    page.on('pageerror',err=>errors.push(err.message));
    const set=async data=>{
      const response=await context.request.post(host+'/api/set',{headers:{Origin:host},data});
      assert.equal(response.status(),200);
    };
    await set({id:'rainbow',rotation:0,paused:true,overlay:false,brightness:255});
    const studio=async()=>{
      await page.goto(host);
      await page.waitForFunction(()=>document.getElementById('connected').textContent==='Online');
      await page.locator('nav [data-go="studio"]').click();
    };
    await studio();
    const sample=await page.evaluate(async()=>{
      const c=document.createElement('canvas'),g=c.getContext('2d');
      c.width=128;c.height=256;
      g.fillStyle='red';g.fillRect(0,0,128,128);
      g.fillStyle='blue';g.fillRect(0,128,128,128);
      const photo=c.toDataURL();
      const stream=c.captureStream(20),chunks=[];
      const recorder=new MediaRecorder(stream,{mimeType:'video/webm;codecs=vp8'});
      recorder.ondataavailable=event=>chunks.push(event.data);
      const ready=new Promise((resolve,reject)=>{
        recorder.onerror=reject;
        recorder.onstop=()=>{
          const reader=new FileReader();
          reader.onload=()=>resolve(reader.result);
          reader.readAsDataURL(new Blob(chunks,{type:'video/webm'}));
        };
      });
      recorder.start();
      for(let i=0;i<30;i++){
        g.fillStyle=i<15?'#00ff00':'#ff00ff';
        g.fillRect(0,0,128,256);
        await new Promise(resolve=>setTimeout(resolve,55));
      }
      recorder.stop();
      stream.getTracks().forEach(track=>track.stop());
      return [photo,await ready];
    });
    const load=async (i,name,mimeType)=>{
      await page.locator('#mediaFile').setInputFiles({name,mimeType,buffer:Buffer.from(sample[i].split(',')[1],'base64')});
      await page.waitForFunction(name=>document.getElementById('mediaName').textContent===name&&
        !document.getElementById('exportMedia').disabled,name);
    };
    const pixel=(x,y)=>page.locator('#mediaCanvas').evaluate((c,[x,y])=>
      Array.from(c.getContext('2d').getImageData(x,y,1,1).data.slice(0,3)),[x,y]);
    await load(0,'portrait.png','image/png');
    await page.locator('#mediaContain').click();
    assert.deepEqual(await pixel(1,1),[0,0,0]);
    assert.deepEqual(await pixel(32,5),[255,0,0]);
    await page.locator('#mediaRotate').click();
    assert.deepEqual(await pixel(5,32),[0,0,255]);
    await page.locator('#copyToPixels').click();
    assert(await page.locator('#artEditor').isVisible());
    await page.locator('#mediaMode').click();
    await page.evaluate(()=>Object.defineProperty(navigator.mediaDevices,'getDisplayMedia',{value:undefined}));
    await page.locator('#replaceYouTube').click();
    await page.locator('#ytInput').fill('https://youtu.be/abcd1234XYZ?t=1s');
    assert(await page.locator('#ytNoShare').isVisible());
    assert(await page.locator('#ytShare').isHidden());
    await page.locator('#ytFile').setInputFiles({name:'sample.webm',mimeType:'video/webm',
      buffer:Buffer.from(sample[1].split(',')[1],'base64')});
    await page.waitForFunction(()=>document.getElementById('mediaName').textContent==='sample.webm'&&
      !document.getElementById('exportMedia').disabled);
    assert.equal(await page.locator('#mediaStart').inputValue(),'1');
    await page.locator('#mediaStart').fill('0');
    const requests=[];
    page.on('request',req=>{
      if(req.url().includes('/api/media/'))requests.push([req.url().split('/').pop(),req.postDataBuffer().length]);
    });
    await page.locator('#mediaSave').click();
    await page.locator('#content button.primary').click();
    await page.locator('#toast').filter({hasText:'Saved to Designs'}).waitFor();
    assert.equal(requests.length,0);
    await page.locator('#replaceYouTube').click();
    await page.locator('#ytInput').fill('https://www.youtube.com/watch?v=abcd1234XYZ');
    await page.locator('#ytReview').waitFor();
    assert.match(await page.locator('#ytSaveTip').innerText(),/latest clip saved/);
    assert.equal(requests.length,0);
    await studio();
    await page.locator('#projects').click();
    await page.locator('#content .project button').first().click();
    await page.locator('#mediaLoaded').waitFor();
    await page.locator('#ytSend').click();
    await page.locator('#home:not([hidden])').waitFor();
    const active=await state();
    assert(active.studio_frames>8&&active.studio_fps===15);
    const chunks=requests.filter(([name])=>name==='chunk');
    assert.equal(chunks.length,Math.ceil(active.studio_frames/8));
    assert(chunks.every(([,length])=>length<=98338&&(length-34)%12288===0));
    await page.locator('#stopStudio').click();
    await page.locator('#showBanner').waitFor({state:'hidden'});
    assert.equal((await state()).studio_remaining,0);
    // A cross-origin link can be opened directly when its owner allows
    // browser access. This recording is shorter than the ten-second default.
    const film=Buffer.from(sample[1].split(',')[1],'base64');
    const direct='https://media.example.org/portrait.webm';
    await context.route(direct,r=>{
      const req=r.request();
      assert(!req.headers().referer && !req.headers().cookie);
      const range=(req.headers().range||'').match(/bytes=(\d+)-(\d*)/);
      const start=range?Number(range[1]):0;
      const end=range?.[2]?Math.min(Number(range[2]),film.length-1):film.length-1;
      const headers={'Access-Control-Allow-Origin':'*','Accept-Ranges':'bytes','Content-Type':'video/webm'};
      if(range)headers['Content-Range']='bytes '+start+'-'+end+'/'+film.length;
      return r.fulfill({status:range?206:200,headers,body:film.subarray(start,end+1)});
    });
    await studio();
    await page.locator('#openYouTube').click();
    await page.locator('#ytInput').fill('https://media.example.org/unavailable.mp4');
    await page.locator('#ytRetry').waitFor();
    await page.locator('#ytInput').fill(direct);
    await page.locator('#ytReview').waitFor();
    assert.equal(await page.locator('#mediaName').innerText(),'portrait.webm');
    assert.equal(await page.locator('#mediaDuration').inputValue(),'10');
    assert.equal(Number(await page.locator('#mediaLength').inputValue()),active.studio_frames);
    assert.equal((await state()).studio_remaining,0);
    assert.deepEqual(errors,[]);
    console.log('PASS  portrait, rotation, video, local save, reload, chunked playback and stop');
  }finally{await browser.close()}
}
test().catch(error=>{console.error(error);process.exitCode=1});
