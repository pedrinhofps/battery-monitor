'use strict'
const palette = ['#ffffff','#c0ccdb','#6f8194','#111c24','#000000','#ff737b','#ffab69','#ffcf83',
                 '#d4f584','#89e5c2','#2cd5ce','#89c6ff','#6786ff','#b597fc','#ed90e6','#ff88ad']
const historyKey = 'io.github.pedrinhofps.batterymonitor.colors'
let recent = []
try {
  const saved = JSON.parse(localStorage.getItem(historyKey) || '[]')
  recent = saved.filter(s => /^#[0-9a-f]{6}$/i.test(s)).slice(0, 8)
} catch {}

function hsv(hex) {
  const [r,g,b] = hex.slice(1).match(/../g).map(n => parseInt(n,16) / 255)
  const v = Math.max(r,g,b), d = v - Math.min(r,g,b)
  const h = d === 0 ? 0 : v === r ? (g-b)/d : v === g ? 2+(b-r)/d : 4+(r-g)/d
  return [(h*60+360)%360, v ? d/v : 0, v]
}
function rgb(h,s,v) {
  return '#' + [5,3,1].map(n => {
    const k = (n + h/60) % 6
    return Math.round(255*v*(1-s*Math.max(0, Math.min(k,4-k,1)))).toString(16).padStart(2,'0')
  }).join('')
}

function colorField(parent, name, target, key, fallback, save, defaultAlpha = 255) {
  const pair = make('div', '', 'pair')
  const chip = make('button', '', 'chip')
  chip.setAttribute('aria-label', 'Paleta · ' + name)
  const hex = make('input')
  hex.type = 'text'
  hex.maxLength = 7
  hex.pattern = '#[a-fA-F0-9]{6}'
  hex.required = true
  hex.setAttribute('aria-label', name)
  pair.append(chip, hex)
  field(parent, name, pair)
  const panel = make('div', '', 'picker')
  panel.hidden = true
  parent.append(panel)
  const alphaKey = key + 'Alpha'
  const initial = () => typeof fallback === 'function' ? fallback() : fallback
  let h, s, v
  const swatches = make('div', '', 'swatches'), history = make('div', '', 'swatches')
  const square = make('div', '', 'sv'), cursor = make('span')
  square.append(cursor)
  const hue = make('input', '', 'hue')
  hue.type = 'range'
  hue.max = 360
  hue.setAttribute('aria-label', 'Tonalidade')
  const opacity = make('input'), value = make('output')
  opacity.type = 'range'
  opacity.max = 255
  opacity.setAttribute('aria-label', 'Opacidade da cor')
  const row = make('div', '', 'row')
  row.append(make('small','Opacidade'), opacity, value)
  const reset = make('button','Restaurar cor')
  panel.append(make('small','Paleta'), swatches, make('small','Recentes'), history,
               make('small','Saturação e brilho'), square, hue, row, reset)
  function remember() {
    if (!hex.validity.valid) return
    recent = [hex.value, ...recent.filter(c => c !== hex.value)].slice(0,8)
    try { localStorage.setItem(historyKey, JSON.stringify(recent)) } catch {}
    fill(history, recent)
  }
  function refresh(color, fromPicker = false) {
    hex.value = color
    if (!fromPicker) [h,s,v] = hsv(color)
    opacity.value = target[alphaKey] ?? defaultAlpha
    value.textContent = Math.round(opacity.value / 2.55) + '%'
    chip.style.backgroundColor = color
    chip.style.opacity = Math.max(.18, opacity.value / 255)
    hue.value = h
    square.style.backgroundColor = 'hsl(' + h + ',100%,50%)'
    cursor.style.left = s*100 + '%'
    cursor.style.top = (1-v)*100 + '%'
  }
  function change(color, picker = false) {
    target[key] = color
    refresh(color, picker)
    save()
  }
  function fill(box, colors) {
    box.replaceChildren()
    for (const color of colors) {
      const b = make('button')
      b.style.backgroundColor = color
      b.title = color
      b.setAttribute('aria-label', color)
      b.onclick = () => { change(color); remember() }
      box.append(b)
    }
    if (!colors.length) box.append(make('small','Sem cores salvas'))
  }
  chip.onclick = () => {
    const opening = panel.hidden
    document.querySelectorAll('.picker').forEach(el => { el.hidden = true })
    panel.hidden = !opening
    if (opening) {
      fill(swatches, palette)
      fill(history, recent)
      refresh(target[key] || initial())
    }
  }
  hex.oninput = () => { if (hex.validity.valid) change(hex.value.toLowerCase()) }
  hex.onchange = remember
  hue.oninput = () => { h = +hue.value; change(rgb(h,s,v), true) }
  hue.onchange = remember
  opacity.oninput = () => { target[alphaKey] = +opacity.value; refresh(hex.validity.valid ? hex.value : initial(), true); save() }
  function point(e) {
    const rect = square.getBoundingClientRect()
    s = Math.max(0, Math.min(1, (e.clientX-rect.left)/rect.width))
    v = Math.max(0, Math.min(1, 1-(e.clientY-rect.top)/rect.height))
    change(rgb(h,s,v), true)
  }
  square.onpointerdown = e => { square.setPointerCapture(e.pointerId); point(e) }
  square.onpointermove = e => { if (square.hasPointerCapture(e.pointerId)) point(e) }
  square.onpointerup = remember
  reset.onclick = () => { delete target[key]; delete target[alphaKey]; refresh(initial()); save() }
  refresh(target[key] || initial())
}
