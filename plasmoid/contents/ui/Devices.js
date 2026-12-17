.pragma library

function ordered(items, ids, key) {
    const list = Array.from(items)
    if (!ids?.length) return list
    const rank = new Map(Array.from(ids, (id, i) => [id, i]))
    // QML engines can reorder equal ranks. Preserve global order for unlisted IDs.
    const position = new Map(list.map((d, i) => [d[key], i]))
    const priority = d => rank.get(d.ParentId) ?? rank.get(d[key]) ?? ids.length
    return list.sort((a, b) => priority(a) - priority(b) || position.get(a[key]) - position.get(b[key]))
}

// Keep flat v1 readings for settings, alert policy, tooltips and expiry.
// Group only validated children. A scalar supplied by Linux remains a scalar.
function groups(cards) {
    const rows = [], sets = new Map()
    for (const d of cards) {
        if (!d.ParentId || !d.Component || d.Id !== d.ParentId + "/" + d.Component) {
            rows.push(d)
            continue
        }
        let group = sets.get(d.ParentId)
        if (!group) {
            group = {Id: d.ParentId, Name: d.GroupName, Kind: "earbuds",
                     Transport: d.Transport, prefs: d.GroupPrefs || {}, Parts: []}
            sets.set(d.ParentId, group)
            rows.push(group)
        }
        group.Parts.push(d)
    }
    for (const group of sets.values()) group.Parts.sort(compareParts)
    return rows
}

function compareParts(a, b) {
    const rank = {left: 0, right: 1, case: 2}
    return (rank[a.Component] ?? 3) - (rank[b.Component] ?? 3)
}

function tooltip(cards, pt) {
    const lines = []
    for (const group of groups(cards)) {
        if (group.Parts) lines.push(group.Name)
        for (const d of group.Parts || [group]) {
            const label = group.Parts ? partName(d, pt) : d.Name
            lines.push(label + "  " + percent(d) + " · " + detail(d, pt))
        }
    }
    return lines.join("\n")
}

function partName(d, pt) {
    if (d.prefs?.name) return d.prefs.name
    if (d.Component === "left") return pt ? "Esquerdo" : "Left"
    if (d.Component === "right") return pt ? "Direito" : "Right"
    if (d.Component === "case") return pt ? "Estojo" : "Case"
    return d.Component
}

function toggle(ids, group, id, checked) {
    const children = group.children || []
    const next = new Set(Array.from(ids))
    if (id === group.id) {
        for (const child of children) next.delete(child.id)
    } else if (next.delete(group.id)) {
        for (const child of children) next.add(child.id)
    }
    if (checked) next.add(id)
    else next.delete(id)
    return Array.from(next)
}

function choices(known, order) {
    const parents = new Map()
    for (const item of known) parents.set(item.id, Object.assign({}, item, {children: []}))
    const rows = []
    for (const item of parents.values()) {
        if (item.parent && parents.has(item.parent)) {
            item.Component = item.id.slice(item.parent.length + 1)
            parents.get(item.parent).children.push(item)
        } else rows.push(item)
    }
    for (const row of rows) row.children.sort(compareParts)
    return ordered(rows, order, "id")
}

function selected(cards, config) {
    return ordered(cards, config.customOrder, "Id").filter(d =>
        !config.manual || config.selectedIds.includes(d.Id) || (d.ParentId && config.selectedIds.includes(d.ParentId)))
}

function initial(d, pt) {
    if (d.Component === "left") return pt ? "E" : "L"
    if (d.Component === "right") return pt ? "D" : "R"
    if (d.Component === "case") return pt ? "Est" : "C"
    return ""
}

function percent(d) {
    if (d.Availability === "unavailable") return "—"
    return d.Level + "%"
}

function status(d, pt) {
    if (d.Availability === "stale") return pt ? "Desatualizada" : "Outdated"
    if (d.Availability !== "current") return pt ? "Indisponível" : "Unavailable"
    if (d.Level <= (d.prefs?.critical ?? 5)) return pt ? "Crítica" : "Critical"
    if (d.Level <= (d.prefs?.low ?? 15)) return pt ? "Baixa" : "Low"
    return ""
}

// Logical IDs from core/catalog.hpp. Both Ghost transports share one ID.
function displayCharge(d) {
    if (d.Id === "usb:373b:12cc:0503:01" || d.Id === "usb:3837:6011:03") return null
    return d.Charge
}

function detail(d, pt) {
    const charge = displayCharge(d)
    const parts = []
    if (d.Transport === "wireless") parts.push(pt ? "Sem fio 2,4 GHz" : "2.4 GHz wireless")
    if (d.Transport === "usb") parts.push("USB")
    if (d.Transport === "bluetooth") parts.push("Bluetooth")
    if (d.Transport === "system") parts.push(pt ? "Sistema" : "System")
    if (d.Connection === "absent") parts.push(pt ? "Desconectado" : "Disconnected")
    else if (d.Connection === "sleeping") parts.push(pt ? "Em suspensão" : "Sleeping")
    else if (d.Fault === "timeout") parts.push(pt ? "Sem resposta" : "Timeout")
    else if (d.Fault && d.Fault !== "none") parts.push(pt ? "Erro de comunicação" : "Communication error")
    if (d.Availability === "stale") parts.push(pt ? "Última leitura desatualizada" : "Outdated reading")
    else if (d.Availability !== "current") parts.push(pt ? "Indisponível" : "Unavailable")
    else if (charge === "charging") parts.push(pt ? "Carregando" : "Charging")
    else if (charge === "full") parts.push(pt ? "Carga completa" : "Fully charged")
    else if (charge === "not_charging") parts.push(pt ? "Sem carregar" : "Not charging")
    else if (charge !== null) parts.push(pt ? "Leitura atual" : "Current reading")
    if (d.Availability === "current" && d.Level <= (d.prefs?.low ?? 15))
        parts.push(d.Level <= (d.prefs?.critical ?? 5) ? (pt ? "Bateria crítica" : "Critical battery") :
            (pt ? "Bateria baixa" : "Low battery"))
    return parts.join(" · ")
}
