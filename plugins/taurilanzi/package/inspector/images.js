'use strict'
// Only inert vector geometry reaches the browser's image decoder. Never mount imported markup.
async function rasterize(file, icon) {
  if (!file || file.size > 4 * 1024 * 1024) throw Error('O limite é 4 MiB.')
  const bytes = new Uint8Array(await file.arrayBuffer())
  let blob
  if (bytes.length >= 24 && bytes.slice(0, 8).join() === '137,80,78,71,13,10,26,10') {
    const header = new DataView(bytes.buffer)
    const w = header.getUint32(16), h = header.getUint32(20)
    if (!w || !h || w > 4096 || h > 4096 || w * h > 12000000) throw Error('PNG grande demais.')
    blob = new Blob([bytes], {type: 'image/png'})
  } else {
    const error = Error('Use PNG ou SVG simples, sem scripts, estilos, imagens internas ou links.')
    if (bytes.length > 256 * 1024) throw error
    const text = new TextDecoder().decode(bytes).replace(/^\s*<\?xml[^?]*\?>/i, '')
    if (/<!|<\?/.test(text)) throw error
    const doc = new DOMParser().parseFromString(text, 'image/svg+xml')
    const root = doc.documentElement
    if (root.localName !== 'svg' || doc.getElementsByTagName('*').length > 600) throw error
    const tags = 'svg g path rect circle ellipse line polyline polygon title desc'.split(' ')
    const attrs = 'xmlns viewBox width height x y rx ry x1 x2 y1 y2 r cx cy d points fill stroke stroke-width stroke-linecap stroke-linejoin stroke-miterlimit stroke-opacity fill-opacity fill-rule opacity transform id'.split(' ')
    for (const node of doc.getElementsByTagName('*')) {
      if (!tags.includes(node.localName) || node.namespaceURI !== 'http://www.w3.org/2000/svg') throw error
      for (const attr of node.attributes) {
        if (!attrs.includes(attr.name) || /url|[\\@]/i.test(attr.value)) throw error
        if (['fill','stroke'].includes(attr.name) && !/^(#[\da-f]{3,8}|[a-z]+|rgba?\([\d.,% ]+\))$/i.test(attr.value)) throw error
      }
    }
    const box = (root.getAttribute('viewBox') || '').trim().split(/[ ,]+/).map(Number)
    let w = parseFloat(root.getAttribute('width')), h = parseFloat(root.getAttribute('height'))
    if (box.length === 4) [, , w, h] = box
    else root.setAttribute('viewBox', '0 0 ' + w + ' ' + h)
    if (!(w > 0 && h > 0 && w <= 100000 && h <= 100000)) throw error
    root.setAttribute('width', Math.max(1, Math.round(512 * w / Math.max(w, h))))
    root.setAttribute('height', Math.max(1, Math.round(512 * h / Math.max(w, h))))
    blob = new Blob([new XMLSerializer().serializeToString(root)], {type: 'image/svg+xml'})
  }
  const url = URL.createObjectURL(blob)
  try {
    const image = new Image()
    await new Promise((resolve, reject) => {
      image.onload = resolve
      image.onerror = () => reject(Error('Não foi possível decodificar a imagem.'))
      image.src = url
    })
    const canvas = document.createElement('canvas')
    const scale = Math.min(1, (icon ? 196 : 452) / Math.max(image.width, image.height))
    canvas.width = Math.max(1, Math.round(image.width * scale))
    canvas.height = Math.max(1, Math.round(image.height * scale))
    canvas.getContext('2d').drawImage(image, 0, 0, canvas.width, canvas.height)
    return canvas.toDataURL('image/png').split(',')[1]
  } finally { URL.revokeObjectURL(url) }
}
