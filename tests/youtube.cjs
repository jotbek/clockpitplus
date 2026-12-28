// Playwright test against the simulator. No YouTube requests or real display
// permissions are needed. A canvas provides a deterministic, silent video track.
'use strict';
const {chromium}=require('playwright');
const assert=require('node:assert/strict');

async function fakePicker(){
  const capture=document.createElement('canvas'),ctx=capture.getContext('2d');
  capture.width=320;capture.height=180;
  window.picker='browser';
  window.tracks=[];
  navigator.mediaDevices.getDisplayMedia=async options=>{
    window.constraints={audio:options.audio,source:options.video.displaySurface,
      self:options.selfBrowserSurface,monitor:options.monitorTypeSurfaces};
    if(window.picker==='deny')throw new DOMException('Denied','NotAllowedError');
    const stream=capture.captureStream(25),track=stream.getVideoTracks()[0];
    const black=window.picker==='black';
    const type=window.picker==='window'?'window':'browser';
    track.getSettings=()=>({displaySurface:type});
    window.tracks.push(track);
    let frame=0;
    const paint=setInterval(()=>{
      if(track.readyState==='ended'){clearInterval(paint);return}
      ctx.fillStyle=black?'black':'#e00000';
      ctx.fillRect(0,0,320,180);
      if(!black){
        ctx.fillStyle=frame++%4<2?'#00ff00':'#0088ff';
        ctx.fillRect(80,30,160,120);
      }
    },35);
    if(window.picker==='pending')await new Promise(resolve=>{window.permit=resolve});
    return stream;
  };
}

async function test(){
  const port=Number(process.env.CLOCKPIT_TEST_PORT||8080);
  assert(Number.isInteger(port)&&port>0&&port<65536);
  const host='http://127.0.0.1:'+port;
  const browser=await chromium.launch({channel:process.env.CLOCKPIT_TEST_CHANNEL||undefined});
  try{
    const context=await browser.newContext({viewport:{width:1250,height:850}});
    const state=async()=>await (await context.request.get(host+'/api/state')).json();
    assert.equal((await state()).stats.driver,'Simulator');
    const external=[],sent=[],errors=[];
    await context.route(url=>url.origin!==host,async route=>{
      const req=route.request(),url=new URL(req.url());
      external.push(req.url());
      assert(!req.headers().referer && !req.headers().cookie);
      if(url.pathname==='/oembed'){
        assert.equal(url.origin,'https://www.youtube.com');
        assert(!url.searchParams.get('url').includes('&'));
        return route.fulfill({headers:{'Access-Control-Allow-Origin':'*'},json:{
          title:'Original film <b>10</b>',author_name:'Pixel artist',
          html:'<iframe src="https://invalid.example/"></iframe>',thumbnail_url:'https://invalid.example/test'
        }});
      }
      if(url.hostname==='i.ytimg.com'){
        return route.fulfill({headers:{'Access-Control-Allow-Origin':'*'},contentType:'image/png',
          body:Buffer.from('iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mP8/x8AAwMCAO+jRZkAAAAASUVORK5CYII=','base64')});
      }
      await route.fulfill({contentType:'text/html',body:'<title>Offline tab</title>'});
    });
    context.on('request',req=>{
      if(req.method()==='POST')sent.push([new URL(req.url()).pathname,req.postDataBuffer().length]);
    });
    const page=await context.newPage();
    page.setDefaultTimeout(7500);
    page.on('pageerror',err=>errors.push(err.message));
    const at=id=>page.locator('#'+id);
    const click=id=>at(id).click();
    const ended=()=>page.evaluate(()=>window.tracks.every(t=>t.readyState==='ended'));
    const share=async type=>{
      await page.evaluate(type=>{window.picker=type},type);
      await click('ytShare');
      if(['browser','black'].includes(type))await at('ytActive').waitFor();
    };
    await page.goto(host,{timeout:25000});
    await page.locator('#connected').filter({hasText:'Online'}).waitFor({state:'attached'});
    await page.evaluate(fakePicker);
    await page.locator('nav [data-go="studio"]').click();
    await click('openYouTube');
    const id='12abc-4XY_z',watch='https://www.youtube.com/watch?v='+id;
    for(const [text,expected] of [
      ['youtu.be/'+id+'?si=drop&t=1m5s',watch+'&t=65s'],
      ['https://m.youtube.com/shorts/'+id+'?feature=share',watch],
      ['https://youtube.com/live/'+id+'#t=15',watch+'&t=15s'],
      ['https://www.youtube-nocookie.com/embed/'+id+'?start=19',watch+'&t=19s'],
      [watch+'&list=ignore&feature=test',watch],
      ['sky & snow','https://www.youtube.com/results?search_query=sky+%26+snow']
    ]){
      await at('ytInput').fill(text);
      assert.equal(await at('ytOpen').getAttribute('href'),expected);
    }
    assert(!external.some(url=>url.includes('search_query')));
    const [popup]=await Promise.all([context.waitForEvent('page'),at('ytInput').press('Enter')]);
    await popup.waitForLoadState();
    assert.equal(popup.url(),'https://www.youtube.com/results?search_query=sky+%26+snow');
    assert(await popup.evaluate(()=>!window.opener&&!document.referrer));
    await popup.close();
    for(const invalid of ['https://example.org/'+id,'https://youtu.be/123','javascript:alert(1)',
      'https://youtube.com@invalid.example/watch?v='+id,'https://youtube.com.example.org/watch?v='+id,
      'https://192.168.1.1/home.mp4','http://example.org/a.webm','https://localhost/a.mp4',
      'https://user@media.example.org/clip.mp4','https://youtube.com/video.mp4']){
      await at('ytInput').fill(invalid);
      assert.equal(await at('ytOpen').getAttribute('href'),null);
      assert.equal(await at('ytInput').getAttribute('aria-invalid'),'true');
    }
    await at('ytInput').fill('https://youtu.be/'+id+'?is=drop&t=12s');
    await at('ytCard').waitFor();
    await page.waitForFunction(()=>document.getElementById('ytThumb').naturalWidth===1);
    assert.equal(await at('ytName').textContent(),'Original film <b>10</b>');
    assert.equal(await at('ytName').locator('b').count(),0);
    assert(!external.some(url=>url.includes('drop')||url.includes('invalid.example')));
    assert.equal(await at('ytCard').getAttribute('href'),watch+'&t=12s');
    assert.equal(await at('ytSeconds').inputValue(),'10');
    assert.equal(await at('ytFPS').inputValue(),'15');
    await share('deny');
    await page.waitForFunction(()=>document.getElementById('ytMessage').textContent.includes('No tab shared'));
    await share('window');
    assert(await ended());
    await share('pending');
    await page.waitForFunction(()=>!!window.permit);
    await click('ytClose');
    await page.evaluate(()=>window.permit());
    await page.waitForFunction(()=>window.tracks.every(t=>t.readyState==='ended'));
    await click('openYouTube');
    await share('black');
    await click('ytStill');
    assert(await ended());
    assert.match(await at('ytMessage').textContent(),/No visible picture/);
    await share('browser');
    assert.deepEqual(await page.evaluate(()=>window.constraints),
      {audio:false,source:'browser',self:'exclude',monitor:'exclude'});
    await at('ytFPS').selectOption('30');
    assert.equal(await at('ytSeconds').getAttribute('max'),'10');
    await at('ytFPS').selectOption('10');
    assert.equal(await at('ytSeconds').getAttribute('max'),'30');
    await click('ytRecord');await click('ytCancel');
    assert.equal(await at('ytFeed').evaluate(v=>v.srcObject.active),true);
    await click('pixelsMode');
    assert(await ended());
    await click('mediaMode');await click('openYouTube');await share('browser');
    await click('ytStill');
    await at('mediaLoaded').waitFor();
    assert(await ended());
    assert(await at('mediaVideo').isHidden());
    await click('replaceYouTube');await share('browser');
    const b=await at('ytSurface').boundingBox();
    await page.mouse.move(b.x+b.width*.3,b.y+b.height*.2);
    await page.mouse.down();
    await page.mouse.move(b.x+b.width*.7,b.y+b.height*.8,{steps:10});
    await page.mouse.up();
    assert(await at('ytSelection').isVisible());
    await at('ytSeconds').fill('1');
    await click('ytRecord');
    await at('mediaLoaded').waitFor();
    assert(await ended());
    assert.equal(await at('mediaLength').inputValue(),'10');
    const sample=await at('mediaCanvas').evaluate(c=>Array.from(c.getContext('2d').getImageData(1,1,1,1).data));
    assert(sample[0]<20 && sample[1]>75,'crop excludes the red surround');
    assert.equal(sent.length,0);
    await click('mediaSend');
    await at('home:not([hidden])').waitFor();
    assert.equal((await state()).studio_frames,10);
    assert.deepEqual(sent.filter(([url])=>url.endsWith('chunk')).map(x=>x[1]),[34+8*12288,34+2*12288]);
    await click('stopStudio');
    await at('showBanner').waitFor({state:'hidden'});
    await page.locator('nav [data-go="studio"]').click();
    await click('replaceYouTube');
    await click('ytQuick');
    await at('ytRecording').waitFor();
    await at('ytReview').waitFor({timeout:22000});
    assert(await ended());
    assert.equal(await at('mediaLength').inputValue(),'150');
    assert.equal(await at('mediaFPS').inputValue(),'15');
    assert.equal(await at('mediaDuration').inputValue(),'10');
    assert.equal((await state()).studio_remaining,0);
    await click('ytSend');
    await at('home').waitFor();
    const ten=await state();
    assert.equal(ten.studio_frames,150);
    assert.equal(ten.studio_fps,15);
    await click('stopStudio');
    await at('showBanner').waitFor({state:'hidden'});
    assert.deepEqual(errors,[]);
    console.log('PASS  links, search, privacy, picker cancellation, crop, still, video and RGB transfer');
  }finally{await browser.close()}
}
test().catch(error=>{console.error(error);process.exitCode=1});
