'use strict';

// Drafts stay in this dialog. The Pi renders previews on a copy of the scene
// with its own fonts and blending rules. Only Apply writes to the device.
(()=>{
  const defaults={layout:'auto',font:'pixel',size:0,opacity:100,backdrop:100,x:50,y:50};
  const t=(en,pl)=>language==='en'?en:pl;
  const clamp=v=>Math.max(0,Math.min(100,Math.round(v)));
  const edit=$('editClock');
  edit.onclick=()=>{
    if(!online||!state)return;
    const dialog=$('modal'),box=el('div',null,'clockEditor');
    const draft={...defaults,...state.clock};
    const controls=[],placements=[],ranges=[];
    let active=true,timer=0,busy=false,dirty=false,revision=0,liveBounds=null,drag=null;
    const alone=state.id==='clock'||current()?.group==='device';
    const stage=el('div',null,'clockStage'),screen=canvas(),outline=el('span',null,'clockBounds');
    screen.id='clockPreview';
    screen.tabIndex=0;
    label(screen,t('Drag to position the time or use the arrow keys','Przeciągnij zegar lub użyj strzałek'));
    outline.setAttribute('aria-hidden','true');
    stage.append(screen,outline);
    const note=el('div',null,'clockPosition');
    const heading=el('strong',t('Position','Pozycja'));
    const grid=el('div',null,'positionGrid');
    grid.setAttribute('role','group');
    grid.setAttribute('aria-label',heading.textContent);
    const hint=el('p',t('Drag the clock or pick a spot.','Przeciągnij zegar lub wybierz punkt.'));
    const hintText=hint.textContent;
    const message=el('p',null,'clockIssue');
    message.setAttribute('role','status');
    message.hidden=true;
    const sample=el('div',null,'clockSample');
    note.append(heading,grid,hint);
    sample.append(stage,note);
    box.append(sample,message);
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
    function options(key,title,items){
      const group=el('div',null,'clockField'),line=el('div',null,'clockOptions');
      line.setAttribute('role','group');line.setAttribute('aria-label',title);
      line.dataset.option=key;
      for(const [value,name] of items){
        const b=button(name,()=>{draft[key]=value;update()},'clockOption');
        b.dataset.choice=String(value);
        controls.push({key,value,b});line.append(b);
      }
      group.append(el('span',title),line);box.append(group);
    }
    options('layout',t('Layout','Układ'),[
      ['auto','Auto'],['inline',t('Inline','Wiersz')],['stacked',t('Stacked','Kolumna')]]);
    options('font',t('Font','Krój'),[
      ['pixel',t('Pixel','Piksele')],['mono','Mono'],['segment',t('Digital','Cyfrowy')]]);
    options('size',t('Size','Rozmiar'),[[0,'Auto'],[1,'S'],[2,'M'],[3,'L'],[4,'XL']]);
    function range(key,title){
      const line=el('div',null,'slider clockRange'),l=el('label',title);
      const r=el('input'),out=el('output');
      r.type='range';r.min=0;r.max=100;r.step=1;r.id='clock-'+key;
      l.htmlFor=r.id;
      out.setAttribute('for',r.id);
      r.oninput=()=>{draft[key]=Number(r.value);update()};
      line.append(l,r,out);box.append(line);
      ranges.push({key,r,out});
    }
    range('opacity',t('Opacity','Krycie'));
    if(!alone)range('backdrop',t('Backdrop','Tło'));
    const use=el('input');
    use.type='checkbox';use.checked=state.overlay;
    if(!alone){
      const toggle=el('label',null,'clockUse');
      toggle.append(use,el('span',t('Show clock over animations','Pokaż zegar na animacjach')));
      box.append(toggle);
    }
    const saveButton=button(t('Apply','Zastosuj'),async()=>{
      saveButton.disabled=true;
      const body={clock:{...draft}};
      if(!alone && use.checked!==state.overlay)body.overlay=use.checked;
      const ok=await send(body);
      if(ok && active){closeModal();nextFrame(0);toast(t('Clock style saved','Zapisano styl zegara'))}
      else if(active){saveButton.disabled=false;message.hidden=false;message.textContent=t('Could not save. Try again.','Nie udało się zapisać. Spróbuj ponownie.')}
    },'primary','check');
    const reset=button(t('Reset','Przywróć'),()=>{Object.assign(draft,defaults);update()},'subtle','undo');
    const actions=el('div',null,'clockFooter');
    actions.append(reset,saveButton);box.append(actions);
    function showBounds(bounds) {
      const [x,y,w,h]=bounds;
      Object.assign(outline.style,{left:x/64*100+'%',top:y/64*100+'%',width:w/64*100+'%',height:h/64*100+'%'});
      outline.hidden=draft.layout==='auto';
    }
    async function renderDraft(){
      if(!active||!dialog.open||busy||!box.isConnected)return;
      const version=revision;
      dirty=false;busy=true;
      try{
        const {bytes,bounds}=await request('clock-preview',{...draft},true);
        if(!active||!box.isConnected||version!==revision)return;
        drawRGB(screen,bytes);
        liveBounds=bounds;showBounds(bounds);
        message.hidden=true;
      }catch{
        message.textContent=t('Preview unavailable. Retrying…','Brak podglądu. Ponawiam…');
        message.hidden=false;
      }finally{
        busy=false;
        if(active && box.isConnected)timer=setTimeout(renderDraft,dirty?50:1200);
      }
    }
    function update(){
      for(const {key,value,b} of controls)pressed(b,draft[key]===value);
      for(const {key,r,out} of ranges){
        r.value=draft[key];slider(r);
        out.textContent=r.value+'%';r.setAttribute('aria-valuetext',out.textContent);
      }
      for(const {b,x,y} of placements)pressed(b,draft.layout!=='auto'&&draft.x===x&&draft.y===y);
      hint.textContent=draft.layout==='auto'?hintText:
        'X '+draft.x+'% · Y '+draft.y+'%';
      if(draft.layout==='auto')outline.hidden=true;
      revision++;dirty=true;
      clearTimeout(timer);
      if(!busy)timer=setTimeout(renderDraft,40);
    }
    function move(x,y) {
      if(draft.layout==='auto')draft.layout=alone?'stacked':'inline';
      draft.x=clamp(x);draft.y=clamp(y);
      if(liveBounds){
        const [, ,w,h]=liveBounds;
        if(w<64||h<64)showBounds([(64-w)*draft.x/100,(64-h)*draft.y/100,w,h]);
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
      if(!e.isPrimary||e.button!==0)return;
      const [x,y]=point(e);
      let [left,top,w,h]=liveBounds||[12,24,40,16];
      const manual=draft.layout!=='auto';
      if(!manual){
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
      const delta={ArrowLeft:[-1,0],ArrowRight:[1,0],ArrowUp:[0,-1],ArrowDown:[0,1]}[e.key];
      if(!delta)return;
      e.preventDefault();e.stopPropagation();
      const step=e.shiftKey?10:1;
      move(draft.x+step*delta[0],draft.y+step*delta[1]);
    };
    dialog.addEventListener('close',()=>{
      active=false;clearTimeout(timer);dialog.classList.remove('clockDialog');
    },{once:true});
    dialog.classList.add('clockDialog');
    modal(t('Clock style','Styl zegara'),box);
    dialog.scrollTop=0;
    update();
  };
})();
