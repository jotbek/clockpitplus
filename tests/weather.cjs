// Run against a disposable simulator. Network calls made by the browser
// are stubbed. The simulated device never receives an enabled location.
'use strict';
const {chromium}=require('playwright');
const assert=require('node:assert/strict');

async function test(){
  const port=Number(process.env.CLOCKPIT_TEST_PORT||8080);
  assert(Number.isInteger(port)&&port>0&&port<65536);
  const host='http://127.0.0.1:'+port;
  const browser=await chromium.launch({channel:process.env.CLOCKPIT_TEST_CHANNEL||undefined});
  try{
    const page=await browser.newPage({viewport:{width:390,height:844},isMobile:true,hasTouch:true,
      permissions:['geolocation'],geolocation:{latitude:48.85849,longitude:2.29446}});
    page.setDefaultTimeout(10000);
    const status=async()=>await (await page.request.get(host+'/api/state')).json();
    assert.equal((await status()).stats.driver,'Simulator');
    const errors=[],queries=[],lookups=[];
    page.on('pageerror',err=>errors.push(err.message));
    const reply=(route,json)=>route.fulfill({json,headers:{'Access-Control-Allow-Origin':host}});
    await page.route('https://geocoding-api.open-meteo.com/**',route=>{
      const q=new URL(route.request().url()).searchParams;
      queries.push(q.get('name'));
      return reply(route,{results:[{name:'Łódź',country_code:'PL',country:'Poland',admin1:'Łódzkie',
        latitude:51.75932,longitude:19.45618}]});
    });
    await page.route('https://api.open-meteo.com/**',route=>{
      const q=new URL(route.request().url()).searchParams;
      lookups.push([q.get('latitude'),q.get('longitude')]);
      return reply(route,{current:{temperature_2m:-7.9,weather_code:71,is_day:0,time:Math.floor(Date.now()/1000)}});
    });
    const click=selector=>page.locator(selector).click();
    const modal=page.locator('#modal');
    const fits=async()=>assert(await modal.evaluate(e=>e.scrollWidth<=e.clientWidth+1&&
      document.documentElement.scrollWidth===window.innerWidth),'no horizontal scrolling');
    const apply=async()=>{
      await click('.clockFooter .primary');await modal.waitFor({state:'hidden'});
    };
    await page.goto(host);
    await page.waitForFunction(()=>online);
    assert(await page.evaluate(()=>send({id:'butterfly',paused:true,overlay:false,weather_location:null,
      details:{weather:{face:false,enabled:false},date:{enabled:false}}})));
    await click('#editDetails');
    assert.deepEqual(lookups,[]);
    await click('#weatherLocate');
    await page.waitForFunction(()=>document.querySelector('.locationCard small').textContent.includes('15'));
    assert.deepEqual(lookups,[['48.86','2.29']]);
    await fits();
    await click('#close');
    assert.equal((await status()).weather.name,'','closing a draft discards coordinates');
    await page.evaluate(()=>{
      navigator.geolocation.getCurrentPosition=(_,fail)=>fail({code:1});
    });
    await click('#editDetails');await click('#weatherLocate');
    assert(await page.locator('.locationNote').isVisible());
    await page.locator('#weatherCity').fill('Łódź');
    await page.locator('#weatherCity').press('Enter');
    await click('.placeResult');
    await page.waitForFunction(()=>document.querySelector('.locationCard small').textContent.includes('15'));
    assert.deepEqual(queries,['Łódź']);
    assert.deepEqual(lookups[1],['51.76','19.46']);
    for(const field of ['face','enabled']){
      const selector='[data-show="'+field+'"]';
      assert.equal(await page.locator(selector).getAttribute('aria-pressed'),'true');
      await click(selector);
    }
    await click('[data-option=units] [data-choice=F]');
    await click('[data-layer=date]');await click('[data-show=enabled]');
    await click('[data-option=format] [data-choice=dot]');
    await page.locator('.anchorPoint').nth(8).click();
    await page.locator('#clockPreview').press('ArrowLeft');
    await apply();
    let s=await status();
    assert.equal(s.weather.name,'Łódź, PL');
    assert.equal(s.weather.status,'off');
    assert(s.details.date.enabled&&!s.details.date.auto&&!s.overlay);
    assert.equal(s.details.date.x,99);assert.equal(s.details.date.y,100);
    assert.equal(s.details.format,'dot');assert.equal(s.details.units,'F');
    assert(await page.evaluate(()=>{
      const backup=settingsData(state);
      return validDetails(backup.details)&&!JSON.stringify(backup).includes('Łódź')&&
        !validDetails({...backup.details,units:'unknown'})&&!validDetails({...backup.details,lat:50});
    }));
    for(const width of [320,390,1120]){
      await page.setViewportSize({width,height:width===320?603:840});
      await click('#editDetails');await fits();
      await click('[data-layer=date]');await fits();
      await click('[data-layer=time]');await fits();
      await click('#close');
    }
    await click('#editDetails');await click('.locationCard .iconBtn');await apply();
    s=await status();
    assert.equal(s.weather.name,'');
    assert.deepEqual(errors,[]);
    console.log('PASS  weather search, GPS permission and denial, rounding, independent overlays, layouts and privacy');
  }finally{await browser.close()}
}
test().catch(error=>{console.error(error);process.exitCode=1});
