'use strict';

// Drafts stay in this dialog. The Pi renders previews on a copy of the scene
// with its own fonts and blending rules. Only Apply writes to the device.
(()=>{
  const defaults={layout:'auto',font:'pixel',size:0,opacity:100,backdrop:100,x:50,y:50,face:'horizon'};
  const t=(en,pl)=>language==='en'?en:pl;
  const clamp=v=>Math.max(0,Math.min(100,Math.round(v)));
  // A location is a draft until Apply. The browser only requests a
  // position after a tap, and drops extra precision before any request.
  function locationPicker(chosen,changed){
    const box=el('div',null,'weatherPlace');
    const card=el('div',null,'locationCard'),placeName=el('strong'),reading=el('small');
    const info=el('div');info.append(placeName,reading);
    const change=button(t('Change','Zmień'),()=>{showSearch(true);input.focus()},'subtle');
    const clear=tool('close',t('Remove location','Usuń lokalizację'),()=>{
      cancel();location=null;sample=null;showSearch(true);chosen(false);
    });
    card.append(symbol('pin'),info,change,clear);
    const find=el('div',null,'locationSearch'),line=el('div',null,'row');
    const input=el('input');input.type='search';input.autocomplete='off';input.id='weatherCity';
    input.maxLength=80;input.placeholder=t('City or town','Miejscowość');
    label(input,t('Search for a city','Wyszukaj miejscowość'));
    const search=tool('search',t('Search','Szukaj'),searchCity);
    search.id='weatherSearch';
    line.append(input,search);
    const results=el('div',null,'placeResults');
    const locate=button(t('Use my location','Użyj mojej lokalizacji'),locateMe,'subtle','pin');
    locate.id='weatherLocate';
    const note=el('div',null,'locationNote');note.setAttribute('role','status');
    const credits=el('small',null,'weatherCredits');
    const source=(text,url)=>{
      const a=el('a',text);a.href=url;a.target='_blank';a.rel='noopener noreferrer';return a;
    };
    credits.append(t('Rounded location · ','Przybliżona lokalizacja · '),
      source('Open-Meteo','https://open-meteo.com/'),' · ',source('GeoNames','https://www.geonames.org/'));
    find.append(line,results,locate);
    box.append(card,find,note,credits);

    let serial=0,controller=null,location,sample;
    const saved=state.weather||{};
    const name=()=>location===undefined?saved.name:location?.name;
    function cancel(){
      ++serial;controller?.abort();controller=null;
      note.textContent='';results.replaceChildren();locate.disabled=false;search.disabled=false;
    }
    function showSearch(visible){
      card.hidden=!name();find.hidden=!visible;
      results.replaceChildren();input.value='';note.textContent='';
      change.hidden=visible;
      placeName.textContent=name()==='My location'?t('My location','Moja lokalizacja'):name()||'';
      refresh();
    }
    function refresh(){
      if(location!==undefined)return;
      const live=state.weather?.name===saved.name?state.weather:saved;
      const status=live.status;
      if(live.current){
        const date=new Date(live.current.time*1000);
        const stamp=date.toLocaleTimeString(language==='en'?'en-GB':'pl-PL',{hour:'2-digit',minute:'2-digit'});
        reading.textContent=(status==='stale'?t('Last reading','Ostatni odczyt'):t('Updated','Aktualizacja'))+' · '+stamp;
      }else reading.textContent=status==='loading'?t('Updating…','Pobieranie…'):
        status==='unavailable'?t('Weather unavailable','Brak pogody'):t('Saved on the clock','Zapisano na zegarze');
    }
    async function get(url){
      const abort=new AbortController();controller=abort;
      const timer=setTimeout(()=>abort.abort(),7000);
      try{
        const res=await fetch(url,{signal:abort.signal,credentials:'omit',referrerPolicy:'no-referrer'});
        if(!res.ok)throw Error();
        return await res.json();
      }finally{clearTimeout(timer)}
    }
    async function choose(name,lat,lon){
      cancel();
      const seq=serial;
      const rounded=n=>Math.round(n*100)/100;
      if(!Number.isFinite(lat)||!Number.isFinite(lon)||Math.abs(lat)>90||Math.abs(lon)>180)return;
      location={name,lat:rounded(lat),lon:rounded(lon)};sample=null;
      showSearch(false);reading.textContent=t('Updating…','Pobieranie…');chosen(true);
      try{
        const query=new URLSearchParams({latitude:location.lat,longitude:location.lon,
          current:'temperature_2m,weather_code,is_day',timeformat:'unixtime'});
        const data=await get('https://api.open-meteo.com/v1/forecast?'+query);
        if(seq!==serial)return;
        const {temperature_2m,weather_code,is_day,time}=data.current;
        if(!Number.isFinite(temperature_2m)||!Number.isInteger(weather_code)||
           ![0,1].includes(is_day)||!Number.isInteger(time))throw Error();
        sample={temperature_2m,weather_code,is_day,time};
        reading.textContent=t('Live preview · updates every 15 min','Podgląd · aktualizacja co 15 min');
        changed();
      }catch{
        if(seq===serial)reading.textContent=t('Preview offline. The clock will retry after Apply.',
          'Brak podglądu. Zegar spróbuje po zapisaniu.');
      }
    }
    async function searchCity(){
      cancel();
      const query=input.value.trim();
      if(query.length<2){note.textContent=t('Enter at least two letters.','Wpisz co najmniej dwie litery.');input.focus();return}
      const seq=serial;
      note.textContent=t('Searching…','Wyszukiwanie…');search.disabled=true;
      try{
        const params=new URLSearchParams({name:query,count:'6',language:language==='pl'?'pl':'en',format:'json'});
        const data=await get('https://geocoding-api.open-meteo.com/v1/search?'+params);
        if(seq!==serial)return;
        for(const row of data.results||[]){
          if(!row.name||!Number.isFinite(row.latitude)||!Number.isFinite(row.longitude))continue;
          const region=[row.admin1,row.country].filter(s=>s&&s!==row.name).join(', ');
          const repeated=data.results.some(other=>other!==row&&other.name===row.name&&other.country_code===row.country_code);
          const title=[row.name,repeated&&(row.admin2||row.admin1),row.country_code].filter(Boolean).join(', ');
          const item=button(null,()=>choose(title,row.latitude,row.longitude),'placeResult');
          item.append(el('strong',row.name),el('small',region));results.append(item);
        }
        note.textContent=results.childElementCount?'':t('No results. Try a nearby town.','Brak wyników. Spróbuj sąsiedniego miasta.');
      }catch{
        if(seq===serial)note.textContent=t('City search unavailable. Try again.','Wyszukiwanie niedostępne. Spróbuj ponownie.');
      }finally{if(seq===serial)search.disabled=false}
    }
    function locateMe(){
      cancel();
      if(!window.isSecureContext||!navigator.geolocation){
        note.textContent=t('Location needs HTTPS or localhost. Search by city instead.',
          'Lokalizacja wymaga HTTPS lub localhost. Wyszukaj miasto.');return;
      }
      const seq=serial;
      note.textContent=t('Locating…','Ustalanie lokalizacji…');locate.disabled=true;
      const failed=error=>{
        if(seq!==serial)return;
        locate.disabled=false;
        note.textContent=error?.code===1?t('Location blocked. Search by city or allow access in your browser.',
          'Brak zgody. Wpisz miasto lub zezwól w przeglądarce.'):
          t('Could not locate you. Try again or enter a city.','Nie udało się ustalić położenia. Wpisz miasto.');
      };
      try{
        navigator.geolocation.getCurrentPosition(({coords})=>{
          if(seq===serial)choose('My location',coords.latitude,coords.longitude);
        },failed,{enableHighAccuracy:false,timeout:10000,maximumAge:300000});
      }catch{failed()}
    }
    input.oninput=cancel;
    input.onkeydown=e=>{
      if(e.key==='Enter'&&!e.isComposing){e.preventDefault();searchCity()}
      e.stopPropagation();
    };
    showSearch(!name());
    return {box,cancel,refresh,has:()=>!!name(),focus:(required=false)=>{
        showSearch(true);
        if(required)note.textContent=t('Choose a city or use your location before applying.',
          'Przed zapisaniem wybierz miasto lub użyj swojej lokalizacji.');
        input.focus();
      },
      save:body=>{if(location!==undefined)body.weather_location=location},
      preview:body=>{
        if(location!==undefined)body.sample=sample&&(Date.now()/1000-sample.time<3600)?sample:null;
      }};
  }

  $('editClock').onclick=()=>openEditor('time');
  $('editDetails').onclick=()=>openEditor('weather');
  function openEditor(initial){
    if(!online||!state)return;
    const dialog=$('modal'),box=el('div',null,'clockEditor');
    // Keep the draft attached to its original animation as the slideshow runs.
    const alone=state.id==='clock'||current()?.group==='device';
    const target=alone?'clock':state.id,moduleName=nameOf(byId(target));
    const original=state.clock,settings=state.details,shown=state.overlay;
    const base=state.position_defaults;
    const draft={...defaults,...original};
    const details={...settings,weather:{...settings.weather},date:{...settings.date}};
    const controls=[],placements=[],ranges=[],visibility=[];
    let active=true,timer=0,busy=false,dirty=false,revision=0,liveBounds=null,drag=null;
    let layer=initial;
    const modern=()=>alone&&(draft.face!=='classic'||layer!=='time');
    const selected=()=>layer==='time'?draft:details[layer];
    const automatic=()=>layer==='time'?draft.layout==='auto':selected().auto;
    const title={time:t('Time','Godzina'),date:t('Date','Data'),weather:t('Weather','Pogoda')};
    const tabs=el('div',null,'clockOptions layerTabs');
    tabs.setAttribute('role','group');tabs.setAttribute('aria-label',t('Edit','Zmień'));
    for(const id of Object.keys(title)){
      const b=button(title[id],()=>switchLayer(id),'clockOption',id==='time'?'clock':id==='date'?'calendar':'weather');
      b.dataset.layer=id;tabs.append(b);
    }
    box.append(tabs);
    const scope=el('div',null,'placementScope'),caption=el('div');
    caption.append(el('strong',moduleName),el('small',t('Position for this module','Pozycja w tym module')));
    const inherit=button(t('Use default','Użyj domyślnej'),()=>{
      Object.assign(selected(),base[layer]);
      liveBounds=null;outline.hidden=true;update();
    },'subtle','undo');
    inherit.id='defaultPosition';
    scope.append(caption,inherit);
    box.append(scope);
    const faces=[
      ['horizon','Horizon',t('A lake at sunrise, daylight, sunset and night. The bottom track follows the seconds.','Jezioro od świtu po noc. Dolny pasek odmierza sekundy.')],
      ['orbit','Orbit',t('A sweep hand, a date window and a 24-hour readout.','Płynny sekundnik, datownik i cyfrowa godzina.')],
      ['metro','Metro',t('Large stacked digits with a small seconds dial.','Duże cyfry w dwóch wierszach i mała tarcza sekund.')],
      ['classic','Classic',t('Pixel clock with a choice of fonts and layouts.','Zegar pikselowy z wyborem kroju i układu.')]
    ];
    const stage=el('div',null,'clockStage'),screen=canvas(),outline=el('span',null,'clockBounds');
    screen.id='clockPreview';
    screen.tabIndex=0;
    label(screen,t('Drag to position the time or use the arrow keys','Przeciągnij zegar lub użyj strzałek'));
    outline.setAttribute('aria-hidden','true');
    outline.hidden=true;
    stage.append(screen,outline);
    const note=el('div',null,'clockPosition');
    const heading=el('strong',t('Position','Pozycja'));
    const grid=el('div',null,'positionGrid');
    grid.setAttribute('role','group');
    grid.setAttribute('aria-label',heading.textContent);
    const hint=el('p',t('Drag or pick a spot.','Przeciągnij lub wybierz punkt.'));
    const hintText=hint.textContent;
    const message=el('p',null,'clockIssue');
    message.setAttribute('role','status');
    message.hidden=true;
    const sample=el('div',null,'clockSample');
    const autoButton=button('Auto',()=>{selected().auto=true;update()},'clockOption');
    autoButton.id='autoPlacement';
    note.append(heading,grid,autoButton,hint);
    const about=el('div',null,'faceAbout'),faceTitle=el('strong'),faceHint=el('p');
    about.append(faceTitle,faceHint);
    sample.append(stage,note,about);
    box.append(sample,message);
    const choices=[];
    if(alone){
      const strip=el('div',null,'facePicker');
      strip.setAttribute('role','group');
      strip.setAttribute('aria-label',t('Clock face','Tarcza zegara'));
      for(const [id,title] of faces){
        const b=button(null,()=>{draft.face=id;update()},'faceChoice'),mini=canvas();
        b.dataset.face=id;
        mini.setAttribute('aria-hidden','true');
        b.append(mini,el('span',title));strip.append(b);
        choices.push({id,b,mini});
      }
      box.append(strip);
    }
    async function drawFaces(){
      for(const {id,mini} of choices){
        if(!active||!box.isConnected)return;
        try {
          const {bytes}=await request('clock-preview',preview(id),true);
          if(active)drawRGB(mini,bytes);
        }catch{ /* The label is still usable if a thumbnail is delayed. */ }
      }
    }
    const guides=[
      [t('Top left','Góra po lewej'),t('Top center','U góry'),t('Top right','Góra po prawej')],
      [t('Middle left','Po lewej'),t('Center','Środek'),t('Middle right','Po prawej')],
      [t('Bottom left','Dół po lewej'),t('Bottom center','U dołu'),t('Bottom right','Dół po prawej')]
    ];
    for(let j=0;j<3;j++)for(let i=0;i<3;i++){
      const x=i*50,y=j*50;
      const b=button(null,()=>move(x,y),'anchorPoint');
      label(b,guides[j][i]);
      b.append(el('span'));
      grid.append(b);placements.push({b,x,y});
    }
    const widgets=el('div',null,'clockWidgets');
    for(const [key,name] of [['face',t('On Clock','Na zegarze')],['enabled',t('On animations','Na animacjach')]]){
      const b=button(name,()=>{
        const style=selected();
        style[key]=!style[key];
        if(layer==='weather'&&style[key]&&!places.has())places.focus();
        update();
      },'displayToggle',key==='face'?'clock':'layers');
      b.dataset.show=key;widgets.append(b);visibility.push({b,key});
    }
    box.append(widgets);
    const places=locationPicker(onPlace,update);
    box.append(places.box);
    const fields=[];
    function onPlace(has){
      const w=details.weather;
      if(!has)w.enabled=w.face=false;
      else if(!w.enabled&&!w.face){w.enabled=!alone;w.face=true}
      update();
    }
    function options(owner,key,title,items,visible){
      const group=el('div',null,'clockField'),line=el('div',null,'clockOptions');
      line.setAttribute('role','group');line.setAttribute('aria-label',title);
      line.dataset.option=key;
      for(const [value,name] of items){
        const b=button(name,()=>{owner()[key]=value;update()},'clockOption');
        b.dataset.choice=String(value);
        controls.push({owner,key,value,b});line.append(b);
      }
      group.append(el('span',title),line);box.append(group);
      fields.push({group,visible});
    }
    const manualTime=()=>layer==='time'&&!modern();
    options(selected,'layout',t('Layout','Układ'),[
      ['auto','Auto'],['inline',t('Inline','Wiersz')],['stacked',t('Stacked','Kolumna')]],manualTime);
    options(selected,'font',t('Font','Krój'),[
      ['pixel',t('Pixel','Piksele')],['mono','Mono'],['segment',t('Digital','Cyfrowy')]],manualTime);
    options(()=>details,'format',t('Format','Format'),[
      ['dmy','28 DEC'],['dot','28.12'],['mdy','12/28']],()=>layer==='date');
    options(()=>details,'units',t('Weather','Pogoda'),[
      ['C','°C'],['F','°F'],['icon',t('Icon only','Tylko ikona')]],()=>layer==='weather');
    options(selected,'size',t('Size','Rozmiar'),[[0,'Auto'],[1,'S'],[2,'M'],[3,'L'],[4,'XL']],manualTime);
    if(!alone)options(selected,'size',t('Size','Rozmiar'),[
      [1,t('Small','Mały')],[2,t('Large','Duży')]],()=>layer!=='time');
    function range(key,title){
      const line=el('div',null,'slider clockRange'),l=el('label',title);
      const r=el('input'),out=el('output');
      r.type='range';r.min=0;r.max=100;r.step=1;r.id='clock-'+key;
      l.htmlFor=r.id;
      out.setAttribute('for',r.id);
      r.oninput=()=>{selected()[key]=Number(r.value);update()};
      line.append(l,r,out);box.append(line);
      ranges.push({key,r,out,line});
    }
    range('opacity',t('Opacity','Krycie'));
    if(!alone)range('backdrop',t('Backdrop','Tło'));
    const use=el('input'),toggle=el('label',null,'clockUse');
    use.type='checkbox';use.checked=shown;use.onchange=update;
    if(!alone){
      toggle.append(use,el('span',t('Show clock over animations','Pokaż zegar na animacjach')));
      box.append(toggle);
    }
    // Send only edited fields so another controller can move a different
    // layer without losing its changes. Treat each position as one unit.
    function changes(before,after,position){
      const patch={};
      for(const key of Object.keys(after)){
        if(after[key]===before[key]||key==='date'||key==='weather')continue;
        patch[key]=after[key];
      }
      if(position&&Object.keys(position).some(key=>key in patch))
        for(const key of Object.keys(position))patch[key]=after[key];
      return patch;
    }
    const saveButton=button(t('Apply','Zastosuj'),async()=>{
      if((details.weather.face||details.weather.enabled)&&!places.has()){
        switchLayer('weather');places.focus(true);return;
      }
      saveButton.disabled=true;
      const body={},clock=changes(original,draft,base.time),badges=changes(settings,details);
      for(const id of ['date','weather']){
        const patch=changes(settings[id],details[id],base[id]);
        if(Object.keys(patch).length)badges[id]=patch;
      }
      if(Object.keys(clock).length)body.clock=clock;
      if(Object.keys(badges).length)body.details=badges;
      if(body.clock||body.details)body.position_module=target;
      places.save(body);
      if(!alone && use.checked!==shown)body.overlay=use.checked;
      const ok=!Object.keys(body).length||await send(body);
      if(ok && active){closeModal();nextFrame(0);toast(t('Clock settings saved','Zapisano ustawienia zegara'))}
      else if(active){saveButton.disabled=false;message.hidden=false;message.textContent=t('Could not save. Try again.','Nie udało się zapisać. Spróbuj ponownie.')}
    },'primary','check');
    const reset=button(t('Reset','Przywróć'),()=>{
      if(layer!=='time'){
        const date=layer==='date';
        Object.assign(selected(),{enabled:false,face:date,auto:true,x:date?0:100,y:date?100:0,size:1,opacity:100,backdrop:78});
        if(date)details.format='dmy';else details.units='C';
      }else if(modern())Object.assign(draft,{face:defaults.face,opacity:100});
      else Object.assign(draft,defaults,{face:draft.face});
      update();
    },'subtle','undo');
    const actions=el('div',null,'clockFooter');
    actions.append(reset,saveButton);box.append(actions);
    function preview(face){
      const data={...draft,layer,details,position_module:target,overlay:layer==='time'||use.checked};
      if(face){data.face=face;data.opacity=100}
      places.preview(data);
      return data;
    }
    function showBounds(bounds) {
      const [x,y,w,h]=bounds;
      Object.assign(outline.style,{left:x/64*100+'%',top:y/64*100+'%',width:w/64*100+'%',height:h/64*100+'%'});
      outline.hidden=modern()||automatic();
    }
    async function renderDraft(){
      if(!active||!dialog.open||busy||!box.isConnected)return;
      const version=revision;
      dirty=false;busy=true;
      try{
        const {bytes,bounds}=await request('clock-preview',preview(),true);
        if(!active||!box.isConnected||version!==revision)return;
        drawRGB(screen,bytes);places.refresh();
        liveBounds=bounds;showBounds(bounds);
        message.hidden=true;
      }catch{
        message.textContent=t('Preview unavailable. Retrying…','Brak podglądu. Ponawiam…');
        message.hidden=false;
      }finally{
        busy=false;
        if(active && box.isConnected)timer=setTimeout(renderDraft,dirty?50:modern()&&!document.hidden?190:1200);
      }
    }
    function switchLayer(id){
      if(layer===id)return;
      layer=id;drag=null;liveBounds=null;outline.hidden=true;dialog.scrollTop=0;
      update();
      if(layer==='time')drawFaces();
    }
    function update(){
      const fixed=modern(),time=layer==='time',style=selected();
      scope.hidden=fixed;
      inherit.disabled=Object.entries(base[layer]).every(([key,v])=>style[key]===v);
      for(const tab of tabs.children)pressed(tab,tab.dataset.layer===layer);
      widgets.hidden=time;
      places.box.hidden=layer!=='weather';
      for(const {key,b} of visibility)pressed(b,style[key]);
      toggle.hidden=!time;
      about.hidden=!fixed;note.hidden=fixed;autoButton.hidden=time;
      pressed(autoButton,automatic());
      box.classList.toggle('faceMode',fixed);
      for(const {group,visible} of fields)group.hidden=!visible();
      for(const {id,b} of choices)pressed(b,draft.face===id);
      if(choices.length)choices[0].b.parentElement.hidden=!time;
      const face=faces.find(([id])=>id===draft.face)||faces[0];
      faceTitle.textContent=face[1];
      faceHint.textContent=time?face[2]:t('The face places this detail automatically. Edit its position from an animation.',
        'Tarcza ustawia położenie. Pozycję na animacjach zmienisz z poziomu animacji.');
      screen.tabIndex=fixed?-1:0;
      label(screen,fixed?face[1]:title[layer]+' · '+t('Drag or use the arrow keys','Przeciągnij lub użyj strzałek'));
      for(const {owner,key,value,b} of controls)pressed(b,owner()[key]===value);
      for(const {key,r,out,line} of ranges){
        line.hidden=alone&&!time;
        r.value=style[key];slider(r);
        out.textContent=r.value+'%';r.setAttribute('aria-valuetext',out.textContent);
      }
      for(const {b,x,y} of placements)pressed(b,!automatic()&&style.x===x&&style.y===y);
      hint.textContent=automatic()?hintText:'X '+style.x+'% · Y '+style.y+'%';
      if(fixed||automatic())outline.hidden=true;
      revision++;dirty=true;
      clearTimeout(timer);
      if(!busy)timer=setTimeout(renderDraft,40);
    }
    function move(x,y) {
      const style=selected();
      if(layer==='time'){
        if(draft.layout==='auto')draft.layout=alone?'stacked':'inline';
      }else{
        style.auto=false;
        if(layer==='date'||places.has())style.enabled=true;
      }
      style.x=clamp(x);style.y=clamp(y);
      if(liveBounds){
        const [, ,w,h]=liveBounds;
        if(w<64||h<64)showBounds([(64-w)*style.x/100,(64-h)*style.y/100,w,h]);
      }
      update();
    }
    function point(e){
      const rect=screen.getBoundingClientRect();
      return [(e.clientX-rect.left)*64/rect.width,(e.clientY-rect.top)*64/rect.height];
    }
    function dragTo(e){
      if(!drag||drag.id!==e.pointerId)return;
      const [x,y]=point(e);
      const axis=(px,offset,length)=>length>=64?50:100*(px-offset)/(64-length);
      move(axis(x,drag.dx,drag.w),axis(y,drag.dy,drag.h));
    }
    screen.onpointerdown=e=>{
      if(modern()||!e.isPrimary||e.button!==0)return;
      const [x,y]=point(e);
      let [left,top,w,h]=liveBounds||[12,24,40,16];
      const manual=!automatic();
      if(!manual&&layer==='time'){
        if(w===64&&h===64){w=38;h=14}
        else if(alone){w=31;h=47}
      }
      const inside=manual && x>=left&&x<=left+w&&y>=top&&y<=top+h;
      drag={id:e.pointerId,w,h,dx:inside?x-left:w/2,dy:inside?y-top:h/2};
      screen.setPointerCapture(e.pointerId);
      dragTo(e);
    };
    screen.onpointermove=dragTo;
    screen.onpointerup=e=>{dragTo(e);drag=null};
    screen.onpointercancel=screen.onlostpointercapture=()=>{drag=null};
    screen.onkeydown=e=>{
      if(modern())return;
      const delta={ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,-1],ArrowDown:[0,1]}[e.key];
      if(!delta)return;
      e.preventDefault();e.stopPropagation();
      const step=e.shiftKey?10:1;
      move(selected().x+step*delta[0],selected().y+step*delta[1]);
    };
    dialog.addEventListener('close',()=>{
      active=false;places.cancel();clearTimeout(timer);dialog.classList.remove('clockDialog');
    },{once:true});
    dialog.classList.add('clockDialog');
    modal(t('Clock & weather','Zegar i pogoda'),box);
    dialog.scrollTop=0;
    update();
    if(layer==='time')drawFaces();
  };
})();
