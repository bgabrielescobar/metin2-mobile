// Original mobile UI. Regenerate with Node and @resvg/resvg-js 2.6.2.
const fs=require('node:fs'), path=require('node:path'), {Resvg}=require('@resvg/resvg-js')
const grad=(id,colors,radial=false)=>{
 const el=radial?'radialGradient':'linearGradient'
 return '<'+el+' id="'+id+'" '+(radial?'cx=".4" cy=".28" r=".75"':'x2="0" y2="1"')+'>'+colors.split(' ').map((c,i,a)=>'<stop offset="'+i/(a.length-1)+'" stop-color="#'+c+'"/>').join('')+'</'+el+'>'
}
let svg='<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="896"><defs>'+
grad('night','bc4433 661f24 250e18 090e16',true)+grad('frost','faffff 93edff 73c7e6 264960')+
grad('g0','ff9180 e9323d a7082c 80091b ff6556')+grad('g1','a1eaff 328ded 1648be 0b276f 609bff')+grad('g2','fff4b1 edb131 b2620b 8b3b0c ffd45c')+
grad('gold','804522 fff0b3 ca9251 945325 fbd687 99613a 573214')+
grad('edge','ffefbc d49e59 593313 b37b40')+
grad('ink','222224 15191b 151719 111216')+
grad('stone','51534e 343b3a 22292b 171a1c 1b2626')+
grad('jade','53c9ac 1d7d72 11534e 0a3838 123e37')+
grad('seal','ee985a ac4329 78231b 451411 6d2416')+
grad('gem','f4ffde 66e1c1 228171 09534d 032327',true)+
grad('orb','f8d789 fa7942 b6351d 5c1411 260e10',true)+
grad('iron','676257 454242 282526 0b1116 080709',true)+
grad('well','070a0e 111518 161918')+
'</defs>'
const gold='url(#gold)',edge='url(#edge)',gem='url(#gem)'
const group=(x,y,body,transform='')=>'<g transform="translate('+x+' '+y+') '+transform+'">'+body+'</g>'
const line=(d,stroke=gold,w=2,fill='none',opacity=1)=>'<path d="'+d+'" fill="'+fill+'" stroke="'+stroke+'" stroke-width="'+w+'" opacity="'+opacity+'"/>'
const circle=(r,fill,stroke='none',w=1)=>'<circle r="'+r+'" fill="'+fill+'" stroke="'+stroke+'" stroke-width="'+w+'"/>'
function plate(w,h,i,c,fill,stroke,weight){
 return line('M'+(i+c)+' '+i+'H'+(w-i-c)+'l'+c+' '+c+'V'+(h-i-c)+'l-'+c+' '+c+'H'+(i+c)+'l-'+c+' -'+c+'V'+(i+c)+'Z',stroke,weight,fill)
}
const diamond=(r,color)=>line('M0 -'+r+'L'+r+' 0 0 '+r+' -'+r+' 0Z','#402314',1,color)
const jewel=diamond(13,edge)+diamond(9,gem)+line('M-6 0L0 -6 6 0 0 -2Z','none',0,'#b4ffe5',.8)
function four(w,h,body){
 return group(0,0,body)+group(w,0,body,'scale(-1 1)')+group(0,h,body,'scale(1 -1)')+group(w,h,body,'scale(-1 -1)')
}
for(let i=0;i<2;i++){
 let detail=line('M13 75V38H26V26H38V13H75 M19 65V45H32V32H45V19H65','#b78448',2.5)+
 line('M7 49V18L18 7H49L43 12H25L12 25V43Z','#593721',1,edge)+
 group(22,22,jewel,'scale(.80)')+line('M13 77l4 -7 3 4 -7 10Z','none',0,'#c89254')
 svg+=group(i*224,0,plate(224,224,3,13,'#0b0809','#060505',4)+plate(224,224,5,13,i?'url(#well)':'url(#ink)',edge,3)+plate(224,224,10,12,'none',i?'#60442c':'#815932',2)+four(224,224,detail))
}
function button(style){
 const field=style=='well'
 return plate(224,80,3,10,'#0e0a0a','#050505',4)+plate(224,80,5,10,'url(#'+style+')',field?'#92663d':gold,3)+
 plate(224,80,9,8,'none',field?'#292727':'#cfaa6a',1)+
 (field?'':line('M16 11H208L215 18V33Q112 44 9 33V18Z','none',0,'#fff0c0',.055)+
 four(224,80,line('M9 31V17L17 9H39L27 14H19L14 19V25Z','#70421e',.6,edge))+
 group(12,40,diamond(6,edge))+group(212,40,diamond(6,edge)))
}
for(let i=0;i<3;i++)svg+=group(448,i*80,button(['stone','jade','seal'][i]))
svg+=group(672,0,button('well'))+group(672,80,button('well')+plate(224,80,5,10,'none','#61dbbc',3))
function medallion(mode){
 const red=mode==4,pressed=mode==1
 const fill=red?'url(#orb)':pressed?gem:'url(#iron)'
 let body=circle(96,'#140e0c','#100c09',4)+circle(92,fill,gold,6)+circle(86,'none','#f2ce83',1.6)+
 circle(75,'none',gold,3)
 for(let i=0;i<4;i++){
   const wing=line('M-56 -67L-31 -81 -13 -85 0 -98 13 -85 31 -81 56 -67 23 -77 12 -76 0 -65 -12 -76 -23 -77Z','#49270f',1.7,edge)+group(0,-82,diamond(9,red?'url(#orb)':gem))
   body+=group(0,0,wing,'rotate('+i*90+')')
 }
 if(mode==2){
   body=circle(91,'#101619b0','#180d08',7)+circle(91,'none',edge,3)+circle(81,'none','#b5905c',2)+circle(48,'none','#b5905c',1)
   for(let i=0;i<4;i++)body+=group(0,0,line('M-17 -64L0 -91 17 -64 0 -72Z','#361e0d',2,gold)+group(0,-92,diamond(6,gem)),'rotate('+90*i+')')
 }
 if(mode==3)body+=circle(67,gem,'#171312',4)+circle(58,'none','#e2deab',2)+group(0,0,jewel,'scale(2.4)')
 if(red){
  // Moonlit dao. The lacquer grip, silk knot and swept edge share one silhouette.
  body+=circle(73,'url(#night)','#f6cb76',2)
  body+=line('M-59 34 C-91 -18 -32 -87 53 -55 C-12 -69 -65 -22 -59 34Z','none',0,'#fff1bd')+
         line('M-54 7 C-44 -45 17 -59 57 -49 C21 -47 -27 -32 -54 7Z','none',0,'#ff9745')+
         line('M-12 55 Q51 50 67 -20 Q68 49 -12 55Z','none',0,'#f69946')
  const steel=line('M-11 28 Q-23 -37 16 -94 Q12 -34 13 28L8 32H-8Z','#180f13',5,'url(#frost)')+
    line('M-8 26Q-15 -33 11 -79 Q-6 -21 -2 23Z','none',0,'#ffffff')+
    line('M8 -56L8 24H1Q-1 -10 8 -56Z','none',0,'#35647a')+
    line('M-6 24Q-4 6 6 1L2 10 9 12 7 25Z','#603720',1,edge)
  const handle=line('M-7 29H7V78H-7Z','#190c0c',4,'#99372c')+
    line('M-6 42L6 49 -6 56 6 63 -6 70M7 42L-6 49 6 56 -6 63 6 70','#ffcd70',2)+
    line('M-30 13L-14 21 -7 19 0 13 9 22 22 18 33 7Q34 31 12 34L4 43H-5L-12 34Q-32 32 -30 13Z','#301b13',3,gold)+
    group(0,28,jewel,'scale(.86)')+group(0,76,diamond(11,edge))+
    line('M-6 77 Q-28 70 -45 47 Q-32 74 -17 82 L-33 79 Q-17 92 -6 85Z','#561315',2,'#e8452a')
  body+=group(0,-3,steel+handle,'rotate(39)')
  body+=line('M37 -83L40 -65 55 -62 40 -60 36 -42 34 -60 18 -63 34 -65Z','none',0,'#fff8db')
 }
 return body
}
for(let i=0;i<5;i++)svg+=group(100+i*200,340,medallion(i))
// Mirrored auspicious clouds, hammered bronze and a jade seal.
const cloud=line('M-12 2C-40 -31 -65 -7 -53 -1C-41 5 -42 -12 -62 -13C-82 -14 -75 5 -102 -1L-87 8C-67 12 -65 -7 -56 -6C-74 9 -41 15 -38 0Q-29 -1 -18 12Z','#462715',1.3,gold)+
 line('M-40 6Q-82 28 -126 6L-195 1 -120 1Q-95 13 -74 10','#58371b',1,edge)+line('M-116 1H-207','#e0b76f',1.8)
svg+=group(220,490,cloud+group(0,0,cloud,'scale(-1 1)')+group(0,0,jewel,'scale(2.3)')+group(0,0,jewel,'scale(1.45)'))
svg+=group(502,492,circle(44,'url(#seal)',gold,4)+line('M-15 -15L15 15 M-15 15L15 -15','#ffdf9b',7))
svg+=group(560,450,plate(448,84,3,14,'url(#ink)',edge,3)+four(448,84,line('M9 32V20L20 9H53L28 14H22L14 22V26Z','none',0,edge)))
svg+=group(0,540,plate(604,100,3,15,'url(#ink)',gold,4)+plate(604,100,9,13,'none','#906336',1.4)+four(604,100,line('M8 34L13 27V18L21 12H35L57 6H16L7 15Z','#52351b',1,edge)))
// Translucent ink layer for full-bleed screens. Independent of vertex alpha.
svg+='<rect x="906" y="6" width="98" height="104" fill="#080e14" opacity=".41"/>'
// Gems, character attributes and the three book tabs. All shapes are vector paths.
const glyph=[
 'M0 18C-5 11 -25 1 -18 -12Q-10 -23 0 -11Q10 -23 18 -12C25 1 5 11 0 18Z',
 'M0 -21C-6 -9 -17 -2 -15 8C-10 26 14 22 15 6Q16 -1 0 -21M-10 2Q-11 11 -2 14Q-8 15 -11 10Z',
 'M0 -21L5 -6 20 -8 9 2 14 18 0 9 -14 18 -9 2 -20 -8 -5 -6Z',
 'M-17 -16L-4 -10 12 5 16 2 20 6 14 10 20 17 17 20 10 14 6 20 2 16 5 12 -10 -4Z M17 -16L10 -4 5 1 0 -4 4 -10Z M-5 2L0 7 -13 20 -20 13Z',
 'M-20 16Q-15 -16 20 -18Q17 -5 10 0L0 1 7 4Q1 11 -9 11L11 -11Z',
 'M0 -21L18 -13 16 5Q14 13 0 21Q-14 13 -16 5L-18 -13ZM0 -14V13Q12 4 11 -9Z',
 'M-19 -15Q-7 -15 0 -9Q7 -15 19 -15V12Q10 9 0 17Q-10 9 -19 12ZM-2 -6L-14 -10V7L-2 10ZM2 -6V10L14 7V-10Z',
 'M-5 -18H5V-5H18V5H5V18H-5V5H-18V-5H-5Z'
]
const colors=['#ec4851','#4aa8f3','#ffc85f','#f08748','#55d9a8','#edc171','#edca8e','#8ce4b9']
for(let i=0;i<8;i++){
 const icon=line(glyph[i],'#211712',1.8,colors[i]).replace('<path','<path fill-rule="evenodd"')
 svg+=group(638+50*i,566,icon)
}
// Each gauge has a recessed channel and a separate, clippable jewel fill.
for(let i=0;i<3;i++){
 const channel=line('M6 25L26 5H474L497 24 473 45H25Z','#160d0c',5,edge)+
  line('M15 25L30 9H472L489 24 472 41H30Z','#452a1a',2,'#0c1017')+
  line('M471 12L484 24 471 38 476 24Z','none',0,gold)+
  line('M2 25L25 1 48 25 25 49Z','#251413',2,gold)+group(25,25,diamond(19,'#160f13'))+
  group(25,25,line(glyph[i],'none',0,colors[i]),'scale(.68)')
 svg+=group(2,642+i*57,channel)
 const fill=line('M2 1H426L438 15 426 29H2Z','none',0,'url(#g'+i+')')+
  line('M2 3H425L431 11Q200 18 2 9Z','none',0,'#ffffff',.17)+
  line('M15 2H184L21 5Z','none',0,'#fff5d1',.7)
 svg+=group(2,815+25*i,fill,'scale(1 .78)')
}
svg+=group(614,618,line('M0 0L93 -2 156 -2 173 -9 188 -3 200 -12 212 -3 227 -9 244 -2 307 -2 400 0 307 2 244 2 227 9 212 3 200 12 188 3 173 9 156 2 93 2Z','#51331d',1,edge)+group(200,0,jewel,'scale(.83)'))
// Moonlit ridge with atmospheric perspective, carved slopes and a watchtower.
let peaks=group(406,92,circle(67,'#886339')+circle(63,'#b78a51'))
for(let j=0;j<10;j++){
 const y=55+j*7
 peaks+=line('M340 '+y+'h132','#f4c67f',1,'none',.1)
}
const ridge=(path,base,facets,tone)=>line(path,'none',0,base)+line(facets,'none',0,tone)
peaks+=ridge('M0 132L16 126 63 85 86 99 118 68 169 96 194 82 248 134 284 96 306 110 329 92 368 117 412 100 449 127 477 91 505 108V248H0Z',
 '#344f50','M8 137L63 85 41 113 44 111 20 135ZM67 130L118 68 99 101 105 91 94 114 95 107 72 131ZM150 130L194 82 182 107 185 100 173 118 175 111ZM258 131L284 96 277 115 280 111ZM284 143L329 92 310 132 312 119 304 133 307 123ZM421 160L477 91 466 118 467 108 455 130 454 124Z','#536c69')
peaks+=ridge('M0 114L31 136 44 130 79 168 148 103 178 123 196 112 231 145 267 134 288 153 343 123 376 146 410 125 461 140 505 107V248H0Z',
 '#213d41','M71 177L148 103 119 150 123 133 106 153 112 141ZM142 151L196 112 181 132 183 126 170 143ZM221 154L267 134 233 155ZM280 169L343 123 327 141 335 137 306 156 316 142ZM367 162L410 125 384 160 389 146Z','#385858')
for(let i=0;i<14;i++){
 const x=(i*83)%407,y=133+(i*13)%66
 peaks+=line('M'+x+' '+y+'q38 -6 100 0q-40 -2 -100 2Z','none',0,'#b8b595',.13)
}
for(let i=0;i<3;i++){
 const roof=line('M-37 -6Q-21 -1 0 -15Q21 -1 37 -6L26 5H-26Z M-18 4H18V21H-18Z','none',0,'#07161d')+
   line('M-12 7v7M-6 7v7M0 7v7M6 7v7M12 7v7','#cc995d',2.4)
 peaks+=group(402,86+i*19,roof,'scale('+(0.68+i*.21)+')')
}
peaks+=line('M401 86L402 56 405 86Z M267 52q7 -4 15 2q3 -10 14 -11q-9 4 -13 16Z M236 65q8 -4 14 2q4 -9 13 -10q-8 4 -12 15Z','none',0,'#48605b')
peaks+=line('M0 157L36 166 61 151 123 197 161 177 240 203 322 180 370 138 430 138 505 176V248H0Z','none',0,'#0b242b')
for(let i=0;i<76;i++){
 const x=(i*71)%493+6,y=199+Math.cos(i*.48)*26
 if(x>359&&x<448)continue
 const s=.24+(i%7)*.105
 peaks+=group(x,y,line('M0 0L-14 -2 -6 -15 -12 -13 -5 -25 -9 -24 -3 -36 -6 -34 0 -52 6 -34 3 -36 9 -24 5 -25 12 -13 6 -15 14 -2Z','none',0,'#091b22'),'scale('+s+')')
}
peaks+=line('M0 161Q85 224 180 216T350 186Q439 203 505 151V248H0Z','none',0,'#071519')
svg+=group(515,642,peaks)

svg+='</svg>'
const image=new Resvg(svg).render()
const bytes=Buffer.from(image.pixels)
// resvg returns premultiplied colors. The Android UI blends straight RGBA.
for(let i=0;i<bytes.length;i+=4){
 const a=bytes[i+3]
 if(a&&a<255)for(let c=0;c<3;c++)bytes[i+c]=Math.min(255,Math.round(bytes[i+c]*255/a))
}
// Fine grain in the metal and lacquer. Fixed seed so builds are reproducible.
let seed=719
for(let i=0;i<bytes.length;i+=4){
 seed=(Math.imul(seed,1664525)+1013904223)>>>0
 if(bytes[i+3]!==255)continue
 const v=((seed>>>24)/255-.5)*Math.min(16,bytes[i+1]*.22)
 for(let j=0;j<3;j++)bytes[i+j]=Math.max(0,Math.min(255,bytes[i+j]+v))
}
fs.writeFileSync(path.join(__dirname,'../plataformas/android/jade.rgba'),bytes)
if(process.argv[2])fs.writeFileSync(process.argv[2],image.asPng())
