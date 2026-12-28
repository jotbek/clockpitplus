// Run only on a disposable simulator with the optional private player.
// Inspect pixels and Web Audio scheduling in memory. Persist no game media.
'use strict';
const assert=require('node:assert/strict');
const {chromium}=require('playwright');

async function test(){
  const port=Number(process.env.CLOCKPIT_TEST_PORT||8080);
  assert(Number.isInteger(port)&&port>0&&port<65536);
  const host='http://127.0.0.1:'+port;
  const browser=await chromium.launch({channel:process.env.CLOCKPIT_TEST_CHANNEL||undefined});
  try{
    const p=await browser.newPage({isMobile:true,hasTouch:true,viewport:{width:390,height:844}});
    p.setDefaultTimeout(20000);
    const state=async()=>await (await p.request.get(host+'/api/state')).json();
    const before=await state();
    assert.equal(before.stats.driver,'Simulator');
    assert(before.game.title && !before.game.active);
    const errors=[],seen=[],feeds=[];
    let preview=0,measure=false;
    p.on('pageerror',err=>errors.push(err.message));
    p.on('request',req=>{
      if(measure&&/\/api\/(frame|preview|state)\b/.test(req.url()))preview++;
      if(req.url().includes('/api/game')){
        const {op,held,pressed,seq,contrast,paused,turn,aim,after}=req.postDataJSON();
        if(op==='stream')feeds.push(Date.now());
        if(seq)seen.push({op,held,pressed,seq,contrast,paused,turn,aim,after});
      }
    });
    p.on('response',r=>{if(r.url().includes('api/game')&&!r.ok())errors.push('HTTP '+r.status())});
    await p.addInitScript(()=>{
      // Simulate a phone that stops acknowledging video while touch input
      // still arrives. No proxy or external network is needed for this test.
      const request=window.fetch;
      window.fetch=(url,options)=>{
        if(window.holdVideo&&String(url).includes('api/game')&&options?.body){
          const data=JSON.parse(options.body);
          if(data.op==='input')options={...options,body:JSON.stringify({...data,after:0})};
        }
        return request(url,options);
      };
      window.report={images:0,samples:0,active:0,peak:0,stereo:0,underruns:0,lead:0};
      const paint=CanvasRenderingContext2D.prototype.putImageData;
      CanvasRenderingContext2D.prototype.putImageData=function(...args){
        if(this.canvas.id==='gameView')report.images++;
        return paint.apply(this,args);
      };
      const start=AudioBufferSourceNode.prototype.start;
      AudioBufferSourceNode.prototype.start=function(at,...args){
        if(this.buffer?.sampleRate===16000&&this.buffer.numberOfChannels===2){
          const l=this.buffer.getChannelData(0),r=this.buffer.getChannelData(1);
          let high=0,different=false;
          for(let i=0;i<l.length;i++){
            high=Math.max(high,Math.abs(l[i]),Math.abs(r[i]));
            if(l[i]!==r[i])different=true;
          }
          if(different)report.stereo++;
          report.peak=Math.max(report.peak,high);
          report.samples+=l.length;
          if(high>0)report.active++;
          if(report.last&&at-report.last>.005)report.underruns++;
          report.last=at+this.buffer.duration;
          report.lead=Math.max(report.lead,at-this.context.currentTime);
        }
        // Keep the automated check silent at the host speakers.
        this.disconnect();
        return start.call(this,at,...args);
      };
    });
    const begin=Date.now();
    await p.goto(host);
    const cadence=await p.evaluate(()=>{
      const rate=16000,quiet=new Int16Array(914),oneTick=quiet.length/2;
      const left=quiet.slice(),right=quiet.slice();
      left[0]=-1;right[right.length-1]=1;
      const adjust=(s,ms)=>gameAudioFrames(s,rate,ms/1000);
      // Reproduce a backed-up queue after a suspended audio clock, then
      // a short queue. Nothing audible may be dropped in either case.
      let ahead=.224;
      for(let n=0;n<8;n++)ahead+=(gameAudioFrames(quiet,rate,ahead)-oneTick)/rate;
      return [Math.round(ahead*1000),adjust(quiet,12),adjust(quiet,64),adjust(quiet,120),
        adjust(left,12),adjust(right,224),adjust(right,12),adjust(left,224)];
    });
    assert.deepEqual(cadence,[81,1289,457,0,457,457,457,457]);
    const launch=p.locator('#gameLaunch');
    await launch.waitFor({state:'visible'});
    console.log('Load',Date.now()-begin,'ms');
    await launch.tap();
    await p.waitForFunction(()=>document.querySelector('#gameStatus').classList.contains('ready')&&report.images>=8);
    await p.locator('#gameHUD').waitFor({state:'visible'});
    assert.equal(await p.locator('#gameHealth').textContent(),'100');
    assert.equal(await p.locator('#gameArmor').textContent(),'0');
    const initialAmmo=Number(await p.locator('#gameAmmo').textContent());
    assert(initialAmmo>0);
    await p.evaluate(()=>{
      const ammo=document.querySelector('#gameAmmo');
      report.ammo=[ammo.textContent];
      new MutationObserver(()=>report.ammo.push(ammo.textContent)).observe(ammo,{childList:true});
    });
    assert.equal(await p.locator('#gameSound').getAttribute('aria-pressed'),'true');
    const running=await state();
    assert(running.game.active);
    const cdp=await p.context().newCDPSession(p);
    const touch=(type,...touchPoints)=>cdp.send('Input.dispatchTouchEvent',{type,touchPoints});
    const stick=await p.locator('#gameStick').boundingBox();
    const fire=await p.locator('#gameFire').boundingBox();
    const left={id:1,x:stick.x+stick.width*.5,y:stick.y+stick.height*.2};
    const right={id:2,x:fire.x+fire.width*.5,y:fire.y+fire.height*.5};
    measure=true;
    const beforeTouch=seen.length;
    await touch('touchStart',left);
    await touch('touchStart',left,right);
    await p.waitForTimeout(1200);
    await touch('touchMove',{...left,x:stick.x+stick.width*.82},right);
    await p.waitForTimeout(450);
    await touch('touchEnd');
    await p.waitForTimeout(220);
    assert(seen.some(q=>(q.held&528)===528),'simultaneous forward and fire');
    assert(seen.some(q=>(q.held&656)===656),'turn while moving and firing');
    assert(seen.some(q=>q.turn>=60&&q.after>0),'report proportional turn and video progress');
    assert.equal(seen.at(-1).turn,0);
    assert(!seen.at(-1).held,'all fingers released');
    const fine={...left,x:stick.x+stick.width*.6,y:stick.y+stick.height*.5};
    await touch('touchStart',fine);await p.waitForTimeout(100);
    await touch('touchEnd');await p.waitForTimeout(100);
    assert(seen.some(q=>q.turn>0&&q.turn<35),'fine aiming with small deflection');
    const glass=await p.locator('#gameView').boundingBox();
    const aim={id:3,x:glass.x+glass.width*.25,y:glass.y+glass.height*.5};
    await touch('touchStart',left);
    await touch('touchStart',left,aim);
    await touch('touchMove',left,{...aim,x:aim.x+glass.width*.25});
    await p.waitForTimeout(120);
    await touch('touchEnd');await p.waitForTimeout(140);
    assert(seen.some(q=>(q.held&16)&&Math.abs(q.aim-256)<=4),'walk and drag the view to turn');
    assert.equal(seen.at(-1).held,0);
    assert(Math.abs(seen.at(-1).aim-256)<=4,'a repeated position does not add another turn');
    assert.equal(feeds.length,1,'one continuous downstream response');
    assert(seen.slice(beforeTouch).every(q=>q.op==='input'),'commands never wait for the media stream');
    // Walking over a pickup or changing weapons can restore the initial count.
    const ammo=await p.evaluate(()=>report.ammo);
    assert(ammo.some(n=>Number(n)!==initialAmmo),'live ammunition '+JSON.stringify(ammo));
    assert.equal(preview,0,'regular preview suspended');
    const audio=await p.evaluate(()=>report);
    console.log('Sound and picture',audio);
    assert(audio.samples>16000&&audio.active>0&&audio.peak>.01&&audio.peak<=1);
    assert(audio.images>=20&&audio.lead<.35);
    const slider=p.locator('#gameTone');
    const setContrast=async level=>{
      await slider.fill(String(level));
      await p.waitForTimeout(150);
      assert.equal(await p.locator('#gameToneValue').textContent(),String(level));
      assert.equal(seen.at(-1).contrast,level);
      assert.equal(await p.evaluate(()=>localStorage.getItem('cp+.gameContrast')),String(level));
    };
    for(const level of [0,27,64,100,38])await setContrast(level);
    assert.equal((await state()).brightness,before.brightness);
    await p.locator('#gameSound').tap();
    const muted=await p.evaluate(()=>report.samples);
    await p.waitForTimeout(300);
    assert.equal(await p.evaluate(()=>report.samples),muted);
    await p.locator('#gameSound').tap();
    await p.locator('#gamePause').tap();
    await p.waitForTimeout(330);
    assert((await state()).game.paused);
    const frozen=await p.evaluate(()=>report.images);
    const led=async()=>await (await p.request.get(host+'/api/frame')).body();
    const atRest=await led();
    await setContrast(100);
    assert(seen.at(-1).paused);
    assert(!(await led()).equals(atRest),'contrast can be evaluated on a stopped scene');
    await setContrast(38);
    assert((await led()).equals(atRest),'reversible without advancing the game');
    const view=p.locator('#gameFraming');
    assert.equal(await view.textContent(),'LED 4:3');
    for(const mode of ['LED Zoom','LED Full','LED 4:3']){
      await view.tap();
      await p.waitForTimeout(140);
      assert.equal(await view.textContent(),mode);
      assert.equal((await led()).equals(atRest),mode==='LED 4:3','reframe a frozen game');
    }
    await p.waitForTimeout(250);
    assert.equal(await p.evaluate(()=>report.images),frozen);
    await p.locator('#gamePause').tap();
    await p.waitForFunction(n=>report.images>n,frozen);
    for(const [w,h] of [[320,568],[568,320],[667,320],[390,844],[844,390],[1152,720]]){
      await p.setViewportSize({width:w,height:h});
      const fits=await p.evaluate(()=>{
        const pad=document.getElementById('gamePad');
        return pad.scrollHeight<=pad.clientHeight+1&&pad.scrollWidth<=pad.clientWidth+1&&
          [...pad.querySelectorAll('button:not([hidden]),#gameStick,#gameView,#gameTone,#gameHealth,#gameArmor,#gameAmmo')].every(node=>{
            const r=node.getBoundingClientRect();
            const top=document.elementFromPoint(r.left+r.width*.5,r.top+r.height*.5);
            return node.contains(top)&&r.top>=0&&r.bottom<=innerHeight+1&&r.right<=innerWidth+1&&r.left>=0;
          });
      });
      assert(fits,'Controller fits '+w+'x'+h);
    }
    await p.keyboard.down('ArrowLeft');
    const profile=async name=>{
      const check=()=>p.evaluate(()=>[performance.now(),report.images,report.samples,
          report.underruns,performance.getEntriesByType('resource').filter(r=>r.name.includes('api/game')).map(r=>[r.startTime,r.duration,r.transferSize])]);
      const first=await check();
      await p.waitForTimeout(2250);
      const last=await check(),seconds=(last[0]-first[0])/1000;
      const req=last[4].filter(r=>r[0]>=first[0]);
      const latencies=req.map(r=>r[1]).sort((a,b)=>a-b);
      const rate=(last[1]-first[1])/seconds;
      if(name==='Smooth')assert(rate>23,'fresh frames in Smooth mode');
      if(name==='LED only')assert.equal(rate,0);
      console.log(name,rate.toFixed(1),'phone fps,',
        Math.round(latencies[Math.floor(req.length*.5)]),'ms median input request,',
        (last[2]-first[2])/16000,'s audio,',last[3]-first[3],'gaps');
    };
    await profile('Smooth');
    await p.locator('#gameQuality').click();
    await p.waitForFunction(()=>document.querySelector('#gameView').width===320);
    await profile('Detail');
    await p.locator('#gameQuality').click();
    await p.locator('#gameView').waitFor({state:'hidden'});
    await profile('LED only');
    await p.locator('#gameQuality').click();
    await p.waitForFunction(()=>document.querySelector('#gameView').width===160);
    await p.keyboard.up('ArrowLeft');
    await p.evaluate(()=>{window.holdVideo=true});
    await p.waitForFunction(()=>document.querySelector('#gameView').width===96);
    await p.evaluate(()=>{window.holdVideo=false});
    await p.waitForFunction(()=>document.querySelector('#gameView').width===160);
    await p.locator('#gameStick').tap();
    measure=false;
    await p.locator('#gameExit').click();
    await p.locator('#gamePad').waitFor({state:'hidden'});
    await p.waitForTimeout(360);
    const after=await state();
    for(const key of ['id','brightness','rotation','speed','slideshow','paused','power'])
      assert.equal(after[key],before[key],key);
    assert(!after.game.active);
    assert.deepEqual(errors,[]);
    console.log('PASS  Game controller, multitouch, Web Audio, pause, modes and return');
  }finally{await browser.close()}
}
test().catch(error=>{console.error(error);process.exitCode=1});
