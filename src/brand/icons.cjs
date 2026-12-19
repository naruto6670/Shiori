// Optional artwork export. Run with @resvg/resvg-js installed. CMake uses the exported ICOs.
const { Resvg } = require('@resvg/resvg-js');
const fs = require('node:fs');
const path = require('node:path');
const write = (name, data) => fs.writeFileSync(path.join(__dirname, name), data);
const palette = {
  shiori: ['#d87481','#b33f58','#8b283f'],
  idle: ['#a69caa','#776f80','#554e5e'],
  pause: ['#9d8191','#644258','#48293d'],
  skip: ['#f7af58','#cc651d','#9b4418']
};
function art(state, small) {
  const [light, mid, deep] = palette[state];
  const mark = 'M58 9H198Q222 9 222 34V231Q222 253 203 243L128 202L53 243Q34 253 34 231V34Q34 9 58 9Z';
  const flower = Array.from({length:5},(_,i)=>
    '<path transform="rotate('+i*72+')" d="M0 -9C-12 -14 -35 -42 -20 -70Q-15 -77 -9 -77L0 -66L9 -77Q15 -77 20 -70C35 -42 12 -14 0 -9Z"/>'
  ).join('');
  const symbol = state === 'pause' ?
    '<rect x="-47" y="-49" width="32" height="98" rx="6"/><rect x="15" y="-49" width="32" height="98" rx="6"/>' :
    state === 'skip' ?
    '<path d="M-63 -51L0 0V-51L65 0L0 51V0L-63 51Z" stroke="#fff9ed" stroke-width="5" stroke-linejoin="round"/>' :
    '<g transform="rotate(-12)">'+flower+'</g><circle r="32"/>' +
    '<path fill="#652a3c" stroke="#652a3c" stroke-width="5" stroke-linejoin="round" d="M-7 -21H7V-7H21V7H7V21H-7V7H-21V-7H-7Z"/>' +
    (small ? '' : [0,90,180,270].map(a=>'<path transform="rotate('+a+')" fill="#ffe8db" d="M-4 -14L0 -19L4 -14Z"/>').join(''));
  return `<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256" viewBox="0 0 256 256">
  <defs><linearGradient id="silk" x1="0" x2=".4" y1="0" y2="1">
    <stop stop-color="${light}"/><stop offset=".57" stop-color="${mid}"/><stop offset="1" stop-color="${deep}"/>
  </linearGradient></defs>
  <path fill="url(#silk)" stroke="#ffe6de" stroke-width="${small?7:3}" d="${mark}"/>
  ${small?'':'<path fill="none" stroke="#ffe3c9" stroke-opacity=".67" stroke-width="2.5" d="M46 230V35Q46 21 60 21H196Q210 21 210 35V230L128 188Z"/>'}
  <g fill="#fff9ed" transform="translate(128 108) scale(${small?1.09:.96})">${symbol}</g>
</svg>`;
}
for (const state of Object.keys(palette)) {
  const primary = state === 'shiori';
  const sizes = primary ? [16,20,24,28,32,40,48,64,96,128,256] : [16,20,24,28,32,40,48,64];
  const head = Buffer.alloc(6+sizes.length*16);
  head.writeUInt16LE(1,2);
  head.writeUInt16LE(sizes.length,4);
  let offset=head.length;
  const images=sizes.map((size,i)=>{
    const png = new Resvg(art(state,size<=32),{fitTo:{mode:'width',value:size}}).render().asPng();
    const pos=6+i*16;
    head[pos]=head[pos+1]=size%256;
    head.writeUInt16LE(1,pos+4);
    head.writeUInt16LE(32,pos+6);
    head.writeUInt32LE(png.length,pos+8);
    head.writeUInt32LE(offset,pos+12);
    offset+=png.length;
    return png;
  });
  write(state+'.ico',Buffer.concat([head,...images]));
  if(primary) {
    write('shiori.svg',art(state,false));
    write('shiori.png',images.at(-1));
  }
}
