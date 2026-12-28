// Disposable simulator only. The default tests never contact a map provider.
// Set CLOCKPIT_NETWORK_MAPS=1 to load real tiles. Search is always local here.
'use strict';
const {chromium}=require('playwright');
const assert=require('node:assert/strict');

async function gestures(p){
  const area=await p.locator('#atlasSquare').boundingBox();
  const x=area.x+area.width/2,y=area.y+area.height/2;
  const coords=()=>p.locator('#atlasCoords').innerText();
  const scale=async()=>await p.locator('#atlasScale').evaluate(el=>el.textContent+' '+el.style.width);
  const pressed=async()=>await p.locator('#atlasTilt').getAttribute('aria-pressed');
  const idle=ms=>p.waitForTimeout(ms);
  const session=await p.context().newCDPSession(p);
  const point=(id,dx,dy)=>({x:x+dx,y:y+dy,id,radiusX:2,radiusY:2});
  const touch=async type=>session.send('Input.dispatchTouchEvent',type);
  async function gesture(positions){
    await touch({type:'touchStart',touchPoints:positions(0)});
    for(let i=1;i<=12;i++){
      await touch({type:'touchMove',touchPoints:positions(i/12)});
      await idle(24);
    }
    await idle(100);
    await touch({type:'touchEnd',touchPoints:[]});
    await idle(850);
  }
  const start=await coords();
  await gesture(t=>[point(1,-75*t,44*t)]);
  assert.notEqual(await coords(),start,'one-finger pan');
  const z=await scale();
  await gesture(t=>[point(1,-35-55*t,0),point(2,35+55*t,0)]);
  assert.notEqual(await scale(),z,'pinch zoom');
  if(await pressed()==='true'){
    await p.locator('#atlasTilt').tap();
    await idle(950);
  }
  assert.equal(await pressed(),'false');
  await gesture(t=>[point(1,-53,51-95*t),point(2,53,51-95*t)]);
  assert.equal(await pressed(),'true','two-finger tilt');
  const degree=()=>p.locator('#atlasNorth i').evaluate(n=>n.style.transform);
  const original=await degree();
  await gesture(t=>[point(1,-72+t*22,-40*t),point(2,72-t*22,40*t)]);
  assert.notEqual(await degree(),original,'twist rotates');
  const before=await coords();
  await p.mouse.move(x+55,y);
  await p.mouse.down();await p.mouse.move(x-40,y-52,{steps:10});await p.mouse.up();
  await idle(850);
  assert.notEqual(await coords(),before,'mouse drag');
  const bearing=await degree();
  await p.mouse.move(x+55,y);
  await p.mouse.down({button:'right'});
  await p.mouse.move(x-33,y+34,{steps:9});await p.mouse.up({button:'right'});
  await idle(900);
  assert.notEqual(await degree(),bearing,'mouse rotation');
  const old=await scale();
  await p.mouse.wheel(0,460);
  await idle(850);assert.notEqual(await scale(),old,'mouse wheel');
  console.log('Pan, pinch, twist, tilt, mouse drag, right-drag and wheel passed');
}

async function test(){
  const port=Number(process.env.CLOCKPIT_TEST_PORT||8080);
  assert(Number.isInteger(port)&&port>0&&port<65536);
  const host='http://127.0.0.1:'+port;
  const browser=await chromium.launch({channel:process.env.CLOCKPIT_TEST_CHANNEL||undefined});
  try{
    const page=await browser.newPage({isMobile:true,hasTouch:true,viewport:{width:390,height:876},locale:'en-US'});
    page.setDefaultTimeout(20000);
    const state=async()=>await (await page.request.get(host+'/api/state')).json();
    assert.equal((await state()).stats.driver,'Simulator');
    if(!process.env.CLOCKPIT_NETWORK_MAPS){
      await page.route('https://tiles.openfreemap.org/**',async route=>{
        const url=new URL(route.request().url()),headers={'access-control-allow-origin':'*'};
        if(url.pathname==='/planet')return route.fulfill({headers,json:{tilejson:'3.0.0',
          tiles:['https://tiles.openfreemap.org/blank/{z}/{x}/{y}.pbf'],minzoom:0,maxzoom:14}});
        return route.fulfill({headers,status:204,body:''});
      });
    }
    const errors=[],queries=[],uploads=[];
    let previews=0;
    page.on('pageerror',err=>errors.push(err.message));
    page.on('request',req=>{
      const u=new URL(req.url());
      if(u.pathname==='/api/atlas/frame'){
        assert.equal(req.postDataBuffer().length,12324);uploads.push(Date.now());
      }
      if(u.pathname.startsWith('/api/preview'))previews++;
    });
    await page.route('https://photon.komoot.io/**',route=>{
      queries.push(new URL(route.request().url()).searchParams.get('q'));
      return route.fulfill({headers:{'access-control-allow-origin':'*'},json:{features:[
        {geometry:{type:'Point',coordinates:[19.9374,50.0616]},properties:{name:'Rynek Główny',city:'Kraków',type:'locality'}},
        {geometry:{type:'Point',coordinates:[21.01,52.23]},properties:{name:'Rynek',city:'Warszawa',type:'street'}}
      ]}});
    });
    await page.goto(host);
    await page.waitForFunction(()=>online);
    assert(await page.evaluate(()=>send({id:'aurora',speed:1,overlay:true,slideshow:0,auto_effect:10})));
    const tap=id=>page.locator('#'+id).tap();
    const modal=page.locator('#atlasPanel');
    await tap('atlasLaunch');
    await page.locator('#atlasStatus.live').waitFor();
    assert(await modal.evaluate(d=>d.scrollWidth<=d.clientWidth+1));
    const starting=previews;
    await gestures(page);
    await page.locator('#atlasAddress').fill('Rynek Główny, Kraków');
    assert.equal(queries.length,0,'no automatic address disclosure');
    await tap('atlasSubmit');
    await page.waitForFunction(()=>$('atlasCoords').innerText.startsWith('50.06160°'));
    assert.equal(queries.length,1);
    await tap('atlasPlace');
    await page.locator('#atlasChoices button').last().click();
    await page.waitForFunction(()=>$('atlasCoords').innerText.startsWith('52.23000°'));
    await page.locator('#atlasAddress').fill('52.2189, 21.0081');
    await tap('atlasSubmit');
    await page.waitForFunction(()=>$('atlasCoords').innerText.startsWith('52.21890°'));
    assert.equal(queries.length,1,'coordinates stay in the browser');
    await tap('atlasOrbit');
    await page.waitForTimeout(1400);
    await tap('atlasOrbit');
    assert.equal(await page.locator('#atlasOrbit').getAttribute('aria-pressed'),'false');
    assert.equal(previews,starting,'no competing LED preview stream');
    await page.setViewportSize({width:1250,height:840});
    await page.waitForTimeout(650);
    await tap('atlasPin');
    await modal.waitFor({state:'hidden'});
    assert((await state()).atlas.pinned);
    assert(uploads.length>8);
    assert(Math.max(...uploads.map(t=>uploads.filter(u=>u>=t&&u<t+1000).length))<=17);
    const rgb=async()=>await (await page.request.get(host+'/api/frame')).body();
    const first=await rgb();
    await page.waitForTimeout(700);
    assert.deepEqual(first,await rgb());
    await tap('atlasResume');
    await page.waitForFunction(()=>!state.atlas.pinned);
    await page.setViewportSize({width:320,height:680});
    await tap('atlasLaunch');
    await page.locator('#atlasStatus.live').waitFor();
    assert(await modal.evaluate(d=>d.scrollWidth<=d.clientWidth+1));
    await tap('atlasClose');
    await page.waitForFunction(()=>!$('atlasPanel').open);
    await page.waitForTimeout(300);
    assert.deepEqual((await state()).atlas,{live:false,pinned:false});
    const sent=uploads.length;
    await page.route('https://tiles.openfreemap.org/**',r=>r.abort('failed'));
    await tap('atlasLaunch');
    await page.waitForFunction(()=>$('atlasStatus').textContent==='Unavailable');
    await page.waitForTimeout(300);
    assert.equal(uploads.length,sent,'no blank frame on tile service failure');
    assert.equal((await state()).atlas.live,false,'failure gives the offline tour control');
    await tap('atlasClose');
    assert.deepEqual(errors,[]);
    console.log('PASS  Atlas camera, lookup, traffic budget, pin and return');
  }finally{await browser.close()}
}
test().catch(error=>{console.error(error);process.exitCode=1});
