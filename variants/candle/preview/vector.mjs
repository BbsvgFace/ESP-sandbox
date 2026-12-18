// Direct conversion of the four cubic segments in candle::Outline.
// The last segment returns to the first point. Coordinates are in viewBox units.
export function curve(values,offset) {
  const point=i=>+values[offset+i].toFixed(3)+' '+(+values[offset+i+1].toFixed(3));
  let d='M'+point(0);
  for(let i=2;i<24;i+=6) d+='C'+point(i)+' '+point(i+2)+' '+point((i+4)%24);
  return d+'Z';
}

export function samplePaths(instance,ms,mood,shape,flags=0,x=0,y=0) {
  const ptr=instance.paths(ms,mood,shape,flags,x,y);
  return new Float32Array(instance.memory.buffer,ptr,202);
}
export const accentOffsets=[98,124,150,176];
export const rgbHex=n=>'#'+n.toString(16).padStart(6,'0');

// Sample the independent idle clock, retaining key times when a control point
// would move over .12 viewBox units from the linearly interpolated trajectory.
// The SVG player interpolates paths continuously, including between samples.
export function idleKeys(instance,shape) {
  const frames=[];
  for(let t=0;t<=40900;t+=10) frames.push(samplePaths(instance,t,0,shape).slice(0,98));
  const last=frames.length-1;
  frames[last]=frames[0];
  const indices=[0];
  function refine(a,b) {
    let split=-1,largest=1;
    for(let i=a+1;i<b;i++) {
      const u=(i-a)/(b-a);
      for(let j=0;j<98;j++) {
        const error=Math.abs(frames[i][j]-(frames[a][j]*(1-u)+frames[b][j]*u));
        const score=error/((j===48||j===97) ? .005 : .12);
        if(score>largest){largest=score;split=i}
      }
    }
    if(split!==-1) {refine(a,split);refine(split,b)}
    else indices.push(b);
  }
  // Bound recursion depth and keep the long, quiet sections cheap.
  for(let i=0;i<last;i+=100)refine(i,Math.min(last,i+100));
  return indices.map(i=>({time:i/last,values:frames[i]}));
}

// Expression loops use a separate instance so exporting never advances the live
// gaze. Ease back to the starting pose while fading the small accents out.
export function expressionKeys(instance,shape,mood,effects=true) {
  if(!mood) return idleKeys(instance,shape);
  const keys=[];
  for(let ms=0;ms<=4800;ms+=30) {
    const values=samplePaths(instance,ms,mood,shape,effects?0:32).slice();
    if(ms>4440){
      const t=(ms-4440)/360,k=t*t*(3-2*t);
      for(let j=0;j<98;j++) values[j]+=k*(keys[0].values[j]-values[j]);
      for(const i of accentOffsets) values[i+25]*=1-k;
    }
    keys.push({time:ms/4800,values});
  }
  return keys;
}

// A single key produces an editable still. Multiple keys add declarative
// animation to the same paths, with no scripts or external dependencies.
export function svgDocument(keys,palette,shapeName,duration=40.9) {
  const [name,shell,light]=palette;
  const timed=keys.length>1;
  const times=timed?keys.map(k=>+k.time.toFixed(7)).join(';'):'';
  function attribute(name,read) {
    const start=read(keys[0].values);
    const values=timed?keys.map(k=>read(k.values)):[start];
    const animation=timed&&values.some(v=>v!==start)
      ? '<animate attributeName="'+name+'" dur="'+duration+'s" repeatCount="indefinite" calcMode="linear" keyTimes="'+times+'" values="'+values.join(';')+'"/>'
      : '';
    return {attr:name+'="'+start+'"',animation};
  }
  const masks=[],groups=[];
  for(const [id,base] of [['left',0],['right',49]]) {
    const eye=attribute('d',v=>curve(v,base));
    const pupil=attribute('d',v=>curve(v,base+24));
    const alpha=attribute('opacity',v=>+v[base+48].toFixed(4));
    const outline='<path '+eye.attr+'>'+eye.animation+'</path>';
    masks.push('<clipPath id="'+id+'-clip" clipPathUnits="userSpaceOnUse">'+outline+'</clipPath>');
    groups.push('<g id="'+id+'-eye" fill="'+shell+'">'+outline+
      '<path id="'+id+'-pupil" fill="'+light+'" clip-path="url(#'+id+'-clip)" '+pupil.attr+' '+alpha.attr+'>'+
      pupil.animation+alpha.animation+'</path></g>');
  }
  for(const base of accentOffsets) {
    if(!keys.some(k=>k.values[base+25]>.001)) continue;
    const path=attribute('d',v=>curve(v,base));
    const alpha=attribute('opacity',v=>+v[base+25].toFixed(4));
    const color=rgbHex(keys[0].values[base+24]);
    groups.push('<path id="accent-'+base+'" fill="'+color+'" '+path.attr+' '+alpha.attr+'>'+
      path.animation+alpha.animation+'</path>');
  }
  return [
    '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 320 240" width="1280" height="960" shape-rendering="geometricPrecision">',
    '<title>'+name+' · '+shapeName+'</title>',
    '<defs>',...masks,'</defs>',
    '<rect id="background" width="320" height="240" fill="#000"/>',...groups,'</svg>'
  ].join('\n');
}
