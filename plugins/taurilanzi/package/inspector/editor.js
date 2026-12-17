'use strict'
const byId = id => document.getElementById(id)
function make(tag, text = '', cls = '') {
  const node = document.createElement(tag)
  node.textContent = text
  node.className = cls
  return node
}
function field(parent, name, control) {
  const row = make('div', '', 'field')
  const label = make('label', name)
  if (control.id) label.htmlFor = control.id
  row.append(label, control)
  parent.append(row)
  return row
}
function button(parent, text, click, title = text) {
  const el = make('button', text)
  el.title = title
  el.setAttribute('aria-label', title)
  el.onclick = click
  parent.append(el)
  return el
}
function connectElgatoStreamDeckSocket(port, uuid, register, info, actionInfo) {
  const {action, context, payload} = JSON.parse(actionInfo)
  const wide = action.endsWith('.dashboard')
  const socket = new WebSocket('ws://127.0.0.1:' + port)
  const send = (event, payload) => socket.send(JSON.stringify({action, context, event, payload}))
  let settings, devices = {}, fonts = [], active = 0, serial = 0, scheduled = 0
  const pending = new Map()
  const limit = wide ? 3 : 1
  function load(data) {
    settings = {...data}
    settings.items = Array.isArray(data?.items) ? data.items.slice(0,limit).map(i => ({...i})) : []
    if (!settings.items.length) settings.items.push({})
    active = Math.min(active, settings.items.length - 1)
    drawDevices()
    drawSections()
  }
  function flush() {
    if (!scheduled) return
    clearTimeout(scheduled)
    scheduled = 0
    if (socket.readyState !== WebSocket.OPEN) return
    send('setSettings', settings)
    // Unplaced keys are staged by the host and need an explicit preview.
    send('sendToPlugin', {settings})
    byId('save').textContent = 'Alterações enviadas ao Taurilanzi'
  }
  function save() {
    if (!scheduled) scheduled = setTimeout(flush, 32)
  }
  window.addEventListener('pagehide', () => { flush(); socket.close() })
  window.addEventListener('change', flush)
  function select(parent, name, o, k, values, fallback, after) {
    const el = make('select')
    el.id = k
    for (const [value, label] of Object.entries(values)) el.add(new Option(label, value))
    el.value = o[k] ?? fallback
    el.onchange = () => { o[k] = el.value; save(); if (after) after() }
    field(parent, name, el)
    return el
  }
  function check(parent, name, o, k, fallback = false, after) {
    const el = make('input')
    el.id = k
    el.type = 'checkbox'
    el.checked = o[k] ?? fallback
    el.onchange = () => { o[k] = el.checked; save(); if (after) after() }
    field(parent, name, el)
  }
  function number(parent, name, o, k, fallback, min, max, after) {
    const pair = make('div', '', 'numbers')
    const slider = make('input'), num = make('input')
    slider.type = 'range'
    num.type = 'number'
    num.id = k
    slider.id = k + 'Slider'
    slider.setAttribute('aria-label', name + ' · controle')
    for (const el of [slider,num]) {
      el.min = min
      el.max = max
      el.value = o[k] ?? fallback
      el.oninput = () => {
        if (!el.value || !el.validity.valid) return
        o[k] = +el.value
        if (after) after(o[k])
        num.value = slider.value = o[k]
        save()
      }
      el.onchange = () => { num.value = slider.value = o[k] ?? fallback }
      pair.append(el)
    }
    field(parent, name, pair)
  }
  function position(parent, o, prefix) {
    number(parent, 'Horizontal', o, prefix+'X', 0, -226, 226)
    number(parent, 'Vertical', o, prefix+'Y', 0, -98, 98)
  }
  function file(parent, o, icon) {
    const el = make('input')
    el.id = icon ? 'iconFile' : 'bgFile'
    el.type = 'file'
    el.accept = '.png,.svg,image/png,image/svg+xml'
    el.onchange = async () => {
      if (!el.files.length) return
      const request = ++serial
      try {
        const importPng = await rasterize(el.files[0], icon)
        pending.set(request, {o, icon})
        send('sendToPlugin', {request, importPng})
      } catch (error) { byId('notice').textContent = error.message }
      el.value = ''
    }
    field(parent,'PNG ou SVG',el)
    if (o[icon?'iconAsset':'bgAsset']) parent.append(make('small','Imagem local importada'))
  }
  function font(parent, o, prefix) {
    const name = prefix === 'label', key = name ? 'labelFont' : 'font'
    const search = make('input')
    search.type = 'search'
    search.id = key
    search.placeholder = 'Pesquisar fontes…'
    search.value = o[key] || ''
    field(parent, name ? 'Fonte do texto' : 'Fonte dos níveis', search)
    const list = make('div', '', 'families')
    const hint = make('small')
    parent.append(list,hint)
    function refresh(open) {
      const value = search.value.trim()
      hint.textContent = !open && value && !fonts.includes(value) ? 'Fonte ausente. Usando a padrão do sistema.' : ''
      list.hidden = !open
      if (!open) return
      list.replaceChildren()
      const choose = family => {
        search.value = o[key] = family
        refresh(false)
        save()
      }
      button(list,'Padrão do sistema',() => choose(''))
      for (const family of fonts.filter(f => f.toLowerCase().includes(value.toLowerCase()))) {
        button(list,family,() => choose(family)).style.fontFamily = family
      }
    }
    search.onfocus = () => refresh(true)
    search.oninput = () => { o[key] = search.value.trim(); refresh(true); save() }
    search.onkeydown = e => { if (e.key === 'Escape') refresh(false) }
    list.onmousedown = e => e.preventDefault()
    search.onblur = () => setTimeout(() => refresh(false), 160)
    refresh(false)
    number(parent,'Tamanho em px',o,prefix+'Size',name?21:54,10,name?64:100)
    number(parent,'Peso',o,prefix+'Weight',name?500:700,100,900)
    select(parent,'Alinhamento',o,prefix+'Align',{left:'Esquerda',center:'Centro',right:'Direita'},'center')
    position(parent,o,prefix)
  }
  function drawDevices() {
    const root = byId('devices'), tabs = byId('tabs')
    root.replaceChildren()
    tabs.replaceChildren()
    const items = settings.items
    function edit(i) { active = i; drawDevices(); drawSections() }
    items.forEach((o,i) => {
      const name = devices[o.id] || (o.id ? 'Indisponível' : 'Selecionar')
      if (wide) {
        const tab = button(tabs,(i+1)+' · '+name,() => edit(i))
        tab.setAttribute('aria-pressed', String(i === active))
      }
      const row = make('div','','row')
      const choice = make('select')
      choice.setAttribute('aria-label','Dispositivo '+(i+1))
      choice.add(new Option('Selecionar dispositivo…',''))
      for (const [id,label] of Object.entries(devices)) {
        const suffix = Object.values(devices).filter(n => n === label).length > 1 ? ' · '+id.slice(-8) : ''
        choice.add(new Option(label+suffix,id))
      }
      if (o.id && !devices[o.id]) choice.add(new Option(name,o.id))
      choice.value = o.id || ''
      choice.onchange = () => { o.id = choice.value; save(); edit(i) }
      if (wide) row.append(make('small',String(i+1)))
      row.append(choice)
      function move(to) {
        items.splice(to,0,items.splice(i,1)[0])
        save()
        edit(to)
      }
      if (i) button(row,'↑',() => move(i-1),'Mover para cima')
      if (i+1 < items.length) button(row,'↓',() => move(i+1),'Mover para baixo')
      if (items.length>1) button(row,'×',() => { items.splice(i,1); save(); edit(0) },'Remover')
      root.append(row)
    })
    byId('add').hidden = items.length >= limit
    byId('add').onclick = () => {
      if (items.length < limit) { items.push({}); save(); edit(items.length-1) }
    }
  }
  function drawSections() {
    const root = byId('sections')
    const opened = [...root.querySelectorAll('details[open]')].map(d => d.id)
    root.replaceChildren()
    const o = settings.items[active]
    const accent = () => o.accent || '#89e5c2'
    const color = (box,name,obj,k,base,alpha) => colorField(box,name,obj,k,base,save,alpha)
    function section(id, name, global = false) {
      const el = make('details')
      el.id = id
      el.open = opened.includes(id)
      const summary = make('summary',name)
      if (wide) summary.append(make('small',global?'Tecla':'Item '+(active+1)))
      el.append(summary)
      root.append(el)
      return el
    }
    function reset(item) {
      for (const key of Object.keys(item)) if (!['id','text','mode'].includes(key)) delete item[key]
    }
    function changed() { save(); drawSections() }
    const layout = section('layout','Layout')
    const presets = make('div','','toolbar')
    layout.append(presets)
    function preset(kind) {
      delete o.free
      for (const key of Object.keys(o)) if (/^(icon|bar|label|percent)(X|Y|Size|Width|Height)$/.test(key)) delete o[key]
      o.percent = true
      o.bar = kind !== 'minimal'
      if (kind === 'classic') {
        const choice = o.iconCollection === 'solid' ? 'iconSolid' : 'icon'
        if (o[choice] === 'hidden') delete o[choice]
        if (o.mode === 'hidden') o.mode = 'auto'
      } else {
        o[o.iconCollection === 'solid' ? 'iconSolid' : 'icon'] = 'hidden'
        o.percentSize = kind === 'minimal' ? 76 : 64
        o.percentY = kind === 'minimal' ? -14 : -20
        if (kind === 'minimal') o.mode = 'hidden'
        else if (o.mode === 'hidden') o.mode = 'auto'
      }
      changed()
    }
    for (const [id,title] of [['classic','Clássico'],['minimal','Mínimo'],['focus','Destaque']])
      button(presets,title,() => preset(id))
    check(layout,'Posição livre',o,'free')
    layout.append(make('small','Sem posição livre, os elementos se ajustam ao espaço disponível. No modo livre, confira possíveis sobreposições na prévia.'))
    if (wide) {
      check(layout,'Divisórias',settings,'dividers',true)
      color(layout,'Cor das linhas',settings,'divider','#ffffff',42)
      button(layout,'Aplicar estilo a todos os itens',() => {
        const {id, text, mode, ...style} = o
        for (const item of settings.items) if (item !== o) { reset(item); Object.assign(item,style) }
        changed()
      })
    }
    const appearance = section('appearance','Aparência')
    select(appearance,'Cor da bateria',o,'battery',{fixed:'Fixa',threshold:'Por limites',gradient:'Por nível · gradiente'},'fixed',drawSections)
    color(appearance,'Destaque',o,'accent','#89e5c2')
    if (['threshold','gradient'].includes(o.battery)) {
      if (o.battery === 'threshold') {
        number(appearance,'Crítico até (%)',o,'critical',15,0,99,v => { o.critical = Math.min(v,(o.warning??30)-1) })
        number(appearance,'Baixo até (%)',o,'warning',30,1,100,v => { o.warning = Math.max(v,(o.critical??15)+1) })
        color(appearance,'Baixo',o,'middle','#ffcf83')
      }
      color(appearance,'Mínimo',o,'low','#ff737b')
      color(appearance,'Máximo',o,'high','#89e5c2')
    }
    appearance.append(make('small','Ícone, texto e barra seguem a bateria até receberem uma cor própria.'))
    button(appearance,'Restaurar aparência do dispositivo',() => { reset(o); if(o.mode==='hidden')o.mode='auto'; changed() })
    button(appearance,'Restaurar aparência da tecla',() => {
      for (const k of Object.keys(settings)) if (!['items','press'].includes(k)) delete settings[k]
      settings.items.forEach(item => {reset(item); if(item.mode==='hidden')item.mode='auto'})
      changed()
    })
    const bg = section('backdrop','Fundo',true)
    const mode = settings.bgMode || (settings.transparent?'transparent':'solid')
    select(bg,'Tipo de fundo',settings,'bgMode',{solid:'Cor sólida',gradient:'Gradiente',image:'Imagem',transparent:'Transparente'},mode,() => {
      settings.transparent = settings.bgMode === 'transparent'
      drawSections()
    })
    if (mode !== 'transparent') {
      if (mode !== 'image') color(bg,'Cor de fundo',settings,'background','#111c24')
      if (mode === 'gradient') {
        color(bg,'Cor final',settings,'end','#375666')
        number(bg,'Direção (°)',settings,'angle',45,0,360)
      }
      if (mode === 'image') {
        file(bg,settings,false)
        select(bg,'Ajuste',settings,'fit',{cover:'Preencher',contain:'Conter',stretch:'Esticar'},'cover')
        number(bg,'Horizontal (%)',settings,'bgX',50,0,100)
        number(bg,'Vertical (%)',settings,'bgY',50,0,100)
      }
      number(bg,'Opacidade (%)',settings,'opacity',100,0,100)
    } else bg.append(make('small','O fundo da tecla será composto pelo Taurilanzi.'))
    const icons = section('icons','Ícones')
    select(icons,'Coleção',o,'iconCollection',{outline:'Outline · Contorno',solid:'Solid · Preenchido'},'outline',drawSections)
    const solid = o.iconCollection === 'solid'
    const choice = solid ? o.iconSolid : o.icon
    if (solid) select(icons,'Ícone',o,'iconSolid',{auto:'Automático',mouse:'Mouse',headset:'Headset',
      keyboard:'Teclado',earbuds:'Fones de ouvido',controller:'Controle',microphone:'Microfone',
      speaker:'Caixa de som',battery:'Bateria',hidden:'Oculto'},'auto',drawSections)
    else select(icons,'Ícone',o,'icon',{auto:'Automático',mouse:'Mouse',headset:'Headset',keyboard:'Teclado',phone:'Telefone',
      gamepad:'Controle',speaker:'Caixa de som',battery:'Bateria',custom:'Imagem própria',hidden:'Oculto'},'auto',drawSections)
    if (choice !== 'hidden') {
      if (choice === 'custom') {
        file(icons,o,true)
        check(icons,'Tingir imagem',o,'tint',false,drawSections)
      }
      if (choice !== 'custom' || o.tint) color(icons,'Cor do ícone',o,'iconColor',accent)
      number(icons,'Tamanho em px',o,'iconSize',52,8,wide && settings.items.length===3?142:188)
      number(icons,'Opacidade (%)',o,'iconOpacity',100,0,100)
      position(icons,o,'icon')
    }
    button(icons,'Restaurar ícone',() => {
      for (const k of Object.keys(o)) if (k.startsWith('icon') || k==='tint') delete o[k]
      changed()
    })
    const levels = section('levels','Porcentagem')
    check(levels,'Mostrar nível',o,'percent',true)
    check(levels,'Usar cor da bateria',o,'levelColor',false,() => { delete o.percentColor; delete o.percentColorAlpha; drawSections() })
    if (!o.levelColor) color(levels,'Cor do nível',o,'percentColor','#ffffff')
    font(levels,o,'percent')
    const text = section('caption','Texto')
    select(text,'Nome',o,'mode',{auto:'Automático',custom:'Personalizado',hidden:'Oculto'},'auto',drawSections)
    if (o.mode==='custom') {
      const el = make('input')
      el.id = 'text'
      el.maxLength = 80
      el.value = o.text || ''
      el.oninput = () => {o.text = el.value; save()}
      field(text,'Legenda',el)
    }
    if (o.mode!=='hidden') {
      color(text,'Cor do texto',o,'labelColor',accent)
      font(text,o,'label')
    }
    const bar = section('gauge','Barra de bateria')
    check(bar,'Mostrar barra',o,'bar',true)
    if (['left','right','case'].some(part => devices[o.id+'/'+part])) {
      check(bar,'Barras por componente',o,'partBars')
      icons.append(make('small','Em conjuntos, escolha um ícone específico para mostrá-lo acima das leituras.'))
    }
    color(bar,'Preenchimento',o,'barColor',accent)
    color(bar,'Trilho',o,'track','#ffffff',44)
    const width = wide ? Math.floor(452/settings.items.length) : 196
    number(bar,'Largura',o,'barWidth',Math.min(194,width-36),8,width-6)
    number(bar,'Altura',o,'barHeight',8,2,36)
    position(bar,o,'bar')
    const behavior = section('behavior','Comportamento',true)
    select(behavior,'Ao pressionar',settings,'press',{none:'Nenhuma ação',open:'Abrir Battery Monitor'},'none')
    if (!['usb:373b:12cc:0503:01','usb:3837:6011:03'].includes(o.id))
      check(behavior,'Indicar carga neste item',o,'showCharge')
  }
  byId('title').textContent = wide ? 'Battery Dashboard' : 'Device Battery'
  socket.onopen = () => {
    socket.send(JSON.stringify({event:register,uuid}))
    load(payload.settings || {})
    send('sendToPlugin',{init:true,settings})
  }
  socket.onmessage = ({data}) => {
    const message = JSON.parse(data)
    if (message.context !== context) return
    const p = message.payload
    if (message.event === 'didReceiveSettings') {
      if (!scheduled && JSON.stringify(p.settings)!==JSON.stringify(settings)) load(p.settings || {})
      return
    }
    if (message.event !== 'sendToPropertyInspector') return
    if ('asset' in p) {
      const task = pending.get(p.request)
      pending.delete(p.request)
      if (!task) return
      if (!p.asset) { byId('notice').textContent = 'Falha ao salvar a imagem local.'; return }
      task.o[task.icon?'iconAsset':'bgAsset'] = p.asset
      byId('notice').textContent = ''
      save()
      drawSections()
      return
    }
    byId('image').src = p.image
    byId('status').textContent = p.ready ? 'Serviço conectado' : 'Serviço indisponível'
    if (p.fonts) { fonts = p.fonts; drawSections() }
    if (JSON.stringify(devices)!==JSON.stringify(p.devices)) {
      const id = settings.items[active].id
      const grouped = list => ['left','right','case'].some(part => list[id+'/'+part])
      const changedGroup = grouped(devices) !== grouped(p.devices)
      devices = p.devices
      drawDevices()
      if (changedGroup) drawSections()
    }
  }
  socket.onclose = () => { byId('status').textContent = 'Host desconectado' }
}
