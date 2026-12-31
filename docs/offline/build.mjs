// SPDX-License-Identifier: GPL-3.0-or-later
// Render only reviewed documentation from this tree. No network requests during rendering.
import {readFileSync as read, existsSync, writeFileSync, mkdirSync} from 'node:fs'
import {resolve, relative, dirname, extname, sep} from 'node:path'
import {fileURLToPath} from 'node:url'
import {marked} from 'marked'
import katex from 'katex'

const here = dirname(fileURLToPath(import.meta.url))
const root = resolve(here, '../..')
const base = 'https://github.com/Accel-Toolkit/LinacLab/blob/main/'
const pages = [
  ['start', 'Manual home', 'docs/manual/README.md'],
  ['desktop', 'Installation & desktop', 'docs/manual/desktop.md'],
  ['lesson', 'First design', 'lessons/first-linac/README.md'],
  ['beam', 'Beam & lattice', 'docs/manual/beam-and-lattice.md'],
  ['rf', 'RF & fields', 'docs/manual/rf.md'],
  ['optimize', 'Optimization', 'docs/manual/optimization.md'],
  ['results', 'Results & plots', 'docs/manual/results.md'],
  ['files', 'Files & command line', 'docs/manual/files.md'],
  ['orion', 'Orion study', 'examples/Orion/README.md'],
  ['compare', 'GenLinWin comparison', 'docs/manual/comparison.md'],
  ['checks', 'Verification', 'VALIDATION.md'],
  ['transcript', 'Video transcript', 'lessons/first-linac/transcript.md']
]
const byPath = new Map(pages.map(([id,,file]) => [resolve(root,file), id]))
const toc = []
const ids = new Set()
const slug = s => s.replace(/<[^>]*>/g, '').replace(/&amp;/g,'&').toLowerCase()
  .replace(/[^\p{L}\p{N}\s_-]/gu,'').replace(/ /g,'-')
const resolveFile = (file, path) => {
  const target = resolve(dirname(file),decodeURIComponent(path))
  if (!target.startsWith(root+sep) || !existsSync(target)) throw Error('Unresolved link '+path+' in '+file)
  return target
}
function render([id,label,path], index) {
  const file=resolve(root,path)
  const math=[]
  const source=read(file,'utf8').replace(/\x60\x60\x60[\s\S]*?\x60\x60\x60|\x60[^\n\x60]+\x60|\$\$[\s\S]+?\$\$|\$[^\n$]+\$/g, block=>{
    if(!block.startsWith('$')) return block
    const n=block.startsWith('$$')?2:1
    math.push(katex.renderToString(block.slice(n,-n),{displayMode:n===2, output:'mathml',throwOnError:true}))
    return 'LLMATH'+(math.length-1)+'END'
  })
  const num=String(index).padStart(2,'0')
  toc.push('<a class="nav" href="#'+id+'"><span>'+num+'</span>'+label+'</a>')
  ids.add(id)
  const html=marked.parse(source,{gfm:true})
    .replace(/LLMATH(\d+)END/g,(_,i)=>math[+i])
    .replace(/<h([23])>(.*?)<\/h\1>/g,(_,depth,title)=>{
      const initial=id+'--'+slug(title)
      let name=initial
      for(let n=1;ids.has(name);n++)name=initial+'-'+n
      ids.add(name)
      return '<h'+depth+' id="'+name+'">'+title+'</h'+depth+'>'
    })
    .replace(/href="([^"]*)"/g,(_,href)=>{
      if(/^https:\/\//.test(href))return 'href="'+href+'"'
      const [dest,fragment]=href.split('#')
      const target=dest?resolveFile(file,dest):file
      const page=byPath.get(target)
      if(page)return 'href="#'+page+(fragment?'--'+decodeURIComponent(fragment):'')+'"'
      return 'href="'+base+encodeURI(relative(root, target).split(sep).join('/'))+(fragment?'#'+fragment:'')+'"'
    })
    .replace(/src="([^"]*)"/g,(_,path)=>{
      const image=resolveFile(file,path)
      const mime={'.png':'png','.svg':'svg+xml','.gif':'gif'}[extname(image)]
      if(!mime)throw Error('Unexpected image '+path)
      return 'src="data:image/'+mime+';base64,'+read(image).toString('base64')+'"'
    })
    .replaceAll('<table>','<div class="table" tabindex="0"><table>').replaceAll('</table>','</table></div>')
  return '<article id="'+id+'"><div class="chapter">'+num+' &nbsp; / &nbsp; '+label+'</div>'+html+'</article>'
}
const content=pages.map(render).join('\n')
const document=read(resolve(here,'reader.html'),'utf8')
  .replace('<!--NAV-->',()=>toc.join('\n')).replace('<!--BODY-->',()=>content)
const missing=[...document.matchAll(/href="#([^"]+)"/g)].map(m=>m[1]).filter(anchor=>!ids.has(anchor))
if(missing.length)throw Error('Unresolved chapter links '+missing.join(', '))
const out=resolve(root,'release','LinacLab-Manual.html')
mkdirSync(dirname(out),{recursive:true})
writeFileSync(out,document)
console.log('Built',out,pages.length,'chapters,',ids.size,'destinations')
