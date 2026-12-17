# Session API v1 / API de sessão v1

Run `./build/release/battery-monitor-service` in the foreground as the session user. Stop with Ctrl+C or SIGTERM. The process acquires the session name before starting any worker. A duplicate exits with code 2. Startup files change only on explicit preference edits. Do not run standalone HID probes alongside this service.

Execute `./build/release/battery-monitor-service` em primeiro plano como usuário da sessão. Encerre com Ctrl+C ou SIGTERM. O processo obtém o nome no barramento de sessão antes de iniciar as consultas. Uma duplicata sai com código 2. Os arquivos de início automático só mudam em edições explícitas. Evite rodar diagnósticos HID avulsos em paralelo com o serviço.

| Contract / Contrato | Value / Valor |
|---|---|
| Session name / Nome | `org.batterymonitor.Service1` |
| Object / Objeto | `/org/batterymonitor/Monitor1` |
| Interface | `org.batterymonitor.Monitor1` |
| Read-only property / Propriedade somente leitura | `Devices` · `a{sv}` |
| Signal / Sinal | `org.freedesktop.DBus.Properties.PropertiesChanged` · `sa{sv}as` |

Read from another terminal. The second command watches changes. / Leia em outro terminal. O segundo comando acompanha mudanças.

```sh
busctl --user --json=short get-property org.batterymonitor.Service1 /org/batterymonitor/Monitor1 org.batterymonitor.Monitor1 Devices
gdbus monitor --session --dest org.batterymonitor.Service1 --object-path /org/batterymonitor/Monitor1
```

Dynamic system entries use hashed keys prefixed by `bt:` or `upower:` and disappear on removal. Each native receiver key is a stable logical ID (`usb:373b:12cc:0503:01` or `usb:3837:6011:03`). Its variant holds an `a{sv}` dictionary. Registered targets remain visible when absent. Duplicate physical matches are ambiguous. Values represent the last completed check and monotonic freshness transitions, not live USB events.

Entradas dinâmicas do sistema usam chaves com hash e prefixos `bt:` ou `upower:` e desaparecem na remoção. Cada chave de receptor nativo é um ID lógico estável (`usb:373b:12cc:0503:01` ou `usb:3837:6011:03`). A variante contém um dicionário `a{sv}`. Alvos registrados permanecem visíveis na ausência. Vários dispositivos físicos correspondentes são ambíguos. Os valores refletem a última consulta concluída e as transições de validade pelo relógio monotônico, sem eventos USB em tempo real.

| Key / Chave | Type / Tipo | Values / Valores |
|---|---|---|
| Name | s | Display name / Nome de exibição |
| Experimental | b | true for ATK / verdadeiro para ATK |
| Connection | s | unknown, absent, responding, sleeping |
| Charge | s | unknown, not_charging, charging, full |
| Fault | s | none, timeout, invalid, access, ambiguous, incompatible, transport |
| Availability | s | unavailable, current, stale |
| Percent | i | 0–100, only when current / apenas quando atual |
| Kind | s | mouse, keyboard, headset, gamepad, phone, speaker, device |
| Transport | s | wireless (2.4 GHz), usb (direct / direto), bluetooth, system |
| LastValidMs | x | Monotonic ms for stale data, same host and boot only / ms monotônicos do dado antigo, apenas no mesmo host e boot |
| Retained | b | Optional ATK timeout extension, stale only / Extensão opcional em timeout ATK, apenas dado antigo |
| LastPercent | i | 0–100, only when stale / apenas quando desatualizado |

Subscribe before the initial Get or GetAll, then replace the entire Devices map on each change. The signal carries the interface name, changed dictionary containing only affected properties, and empty invalidated list. Repeated identical states are silent. Clear client data when the owner disappears and fetch again on replacement. Ignore unknown keys and treat unknown states conservatively. Breaking changes require a new major version. Devices remains read-only. No refresh or HID methods. The service does not change OS permissions for other processes.

Assine antes do Get ou GetAll inicial e substitua o mapa Devices inteiro a cada mudança. O sinal contém o nome da interface, dicionário com as propriedades afetadas e lista vazia de campos invalidados. Estados idênticos não geram sinais. Limpe os dados do cliente se o proprietário desaparecer e leia novamente na substituição. Ignore chaves desconhecidas e trate estados desconhecidos com cautela. Mudanças incompatíveis exigem nova versão principal. Devices permanece somente leitura. Não há métodos de atualização forçada ou HID. O serviço não altera permissões do sistema para outros processos.

Never substitute zero for a missing value. Use only current Percent for notifications. By default LastPercent expires 60 seconds after success. Only an explicit Retained=true permits older stale values. A timeout does not establish sleep, absence, discharge or charging. See M06.

Nunca substituir um valor ausente por zero. Usar somente Percent atual para notificações. Por padrão LastPercent expira 60 segundos após a leitura válida. Somente Retained=true permite dados antigos além desse prazo. Timeout não comprova suspensão, ausência, descarga ou carregamento. Consulte M06.

M16.1 development build · Direct USB 373b:128a rev 0520 uses the existing ATK key. With both devices present, prefer USB only when their nonempty serials match. A mismatch or missing serial prevents polling the pair. A transport change clears LastPercent immediately, including when access fails. Charging comes from the reply flag alone.

Versão de desenvolvimento M16.1 · USB direto 373b:128a rev 0520 usa a chave ATK existente. Com os dois presentes, priorizar USB apenas quando as séries não vazias coincidirem. Série diferente ou ausente impede consultar o par. A troca de transporte limpa LastPercent imediatamente, inclusive em falha de acesso. O indicador da resposta determina o estado de carga.

## Preferences / Preferências

Read-only string / Texto somente leitura `SettingsJson` · `UpdateSettings(s expected, s id, s patch) → s`.

Use GetAll and subscribe to PropertiesChanged. Replace only supplied properties. Pass the exact current SettingsJson string as expected and a JSON object as patch. Empty ID selects general preferences. Stable IDs select a known device. Results are ok, conflict (reload before retry), unknown, invalid or storage. Never replace an entire document from a client. Original Devices names remain provider data. Apply name overrides by ID.

Use GetAll e assine PropertiesChanged. Substitua apenas as propriedades recebidas. Envie a string SettingsJson atual exata em expected e um objeto JSON em patch. ID vazio seleciona ajustes gerais. IDs estáveis selecionam dispositivos conhecidos. Resultados possíveis são ok, conflict (reler antes de repetir), unknown, invalid ou storage. O cliente nunca substitui o documento inteiro. Nomes em Devices continuam vindos do provider. Aplique nomes personalizados por ID.

| v1 field / Campo v1 | Values / Valores |
|---|---|
| version | 1 |
| general | theme system/light/dark, language en/pt_BR, close continue/hide/quit, autostart, tray, showDisconnected (bool) |
| devices[] | ordered / em ordem · id, original, kind, transport (read-only / somente leitura) |
| name, icon | ≤80, empty for original / vazio para original · auto, Kind or/ou SHA-256.png |
| keepLast | Optional boolean, ATK only, off by default / Booleano opcional só para ATK, desativado por padrão |
| mode, color, visibility | threshold/gradient/fixed, #RRGGBB, inherit/show/hide |
| critical, low | 0 ≤ critical < low ≤ 100 |
| notifyLow, notifyCritical, connected, disconnected, full | bool |
| special patches / alterações especiais | `{"move":-1}` ↑ · `{"move":1}` ↓ · `{"reset":true}` |

## Session lifecycle / Ciclo da sessão

| Interface | Member / Membro | Meaning / Significado |
|---|---|---|
| Monitor1 | `AutostartActive: b` | Read-only effective XDG entry, independent of the installation default / Entrada XDG efetiva somente leitura, independente do padrão de instalação |
| Monitor1 | `StopMonitoring()` | Explicit session-wide shutdown / Encerramento explícito para toda a sessão |
| Monitor1 | `Stopping()` | Best-effort shutdown signal. Watch the name owner too / Sinal de encerramento sem garantia de entrega. Acompanhe também o proprietário |
| org.batterymonitor.Desktop1 at /Desktop | `Show(s page)`, `Close()` | Show an existing window or follow its close preference / Exibir janela existente ou aplicar sua preferência ao fechar |

The desktop bus name matches its interface. Pages are devices, widget, settings, customize and notifications. Ordinary client exit must never call StopMonitoring unless the user chose quit. Setting autostart or resetting general preferences updates the user entry. A client should display AutostartActive. Service1 sends org.freedesktop.Notifications.Notify without activation, exports org.kde.StatusNotifierItem at /StatusNotifierItem and com.canonical.dbusmenu at /Menu on a dedicated optional session connection. There is no notification history or manual trigger API.

O nome do desktop coincide com sua interface. Páginas disponíveis são devices, widget, settings, customize e notifications. Sair de um cliente comum só deve chamar StopMonitoring quando o usuário escolheu quit. Alterar autostart ou restaurar preferências gerais atualiza a entrada do usuário. O cliente deve mostrar AutostartActive. Service1 envia org.freedesktop.Notifications.Notify sem ativação, publica org.kde.StatusNotifierItem em /StatusNotifierItem e com.canonical.dbusmenu em /Menu numa conexão de sessão opcional dedicada. Sem histórico ou método para disparar alertas manuais.


With keepLast enabled for ATK, the same verified USB instance may continue displaying LastPercent during battery timeouts. The service stores no reading on disk. Changing transport or instance, losing the target or failing identity checks invalidates it. The desktop shows age and Plasma reports freshness in the tooltip. Percent and charge are never extended. Other devices keep their existing behavior.

Com keepLast ativo para o ATK, a mesma instância USB verificada pode continuar exibindo LastPercent em timeouts de bateria. Nenhuma leitura é gravada em disco. Troca de transporte ou instância, ausência ou falha de identidade invalidam o dado. O desktop mostra a idade e o Plasma informa a atualidade no tooltip. A opção não prolonga Percent nem o estado de carga. Os demais dispositivos mantêm o comportamento anterior.

## M16.3.1 · Proposal only / Apenas proposta

No v1 change. The Qt-free components.hpp prototype is exercised only by tests. A future optional Components map could key left, right and case within a parent. Each child would carry Availability, Charge, optional Percent or stale LastPercent and its own monotonic LastValidMs. Missing is distinct from 0%. No averaging or copying charge between children. Preserve a source-supplied global level only. Validate old clients before adding fields. If they reject component-only parents, expose a separate optional interface keyed by device ID. On identity loss clear children. Desktop could list children, Plasma and future Taurilanzi could select a component. No automatic component notifications or UI until source semantics are verified.

Sem mudança na v1. O protótipo components.hpp sem Qt só é usado em testes. Um futuro mapa opcional Components poderia identificar left, right e case dentro do aparelho. Cada componente teria Availability, Charge, Percent opcional ou LastPercent desatualizado e LastValidMs monotônico próprio. Ausência difere de 0%. Sem média nem propagação da carga entre componentes. Manter nível global apenas se fornecido pela fonte. Validar clientes antigos antes de adicionar campos. Se recusarem pais só com componentes, expor interface opcional separada por ID do dispositivo. Limpar componentes ao perder identidade. Desktop poderia listar componentes, Plasma e futuro Taurilanzi poderiam selecionar um. Sem alertas automáticos ou interface até confirmar a semântica da fonte.

## M16.3.2–3 · v1

Legacy USB keys remain visible. New experimental mouse keys use usb, VID, profile PID and a deterministic 64-bit local hash of the USB serial or, if missing, USB topology. Port fallback is weaker, can change across ports and can reuse preferences on replacement. No raw serial or path on D-Bus. Same key and duplicate endpoints yield ambiguity, except documented cable/receiver pairs with matching serials where cable wins. A dynamic instance gets one absent cycle before eviction. Settings survive removal. Only Ghost uses keepLast.

As chaves USB antigas continuam visíveis. As novas usam usb, VID, PID do perfil e hash local determinístico de 64 bits da série USB ou, se ausente, da topologia USB. A porta é uma alternativa mais fraca, pode mudar e pode reaproveitar preferências na substituição. Sem série ou caminho bruto no D-Bus. Endpoints duplicados com mesma chave geram ambiguidade, salvo pares documentados com série igual, nos quais o cabo prevalece. Uma instância dinâmica fica ausente por um ciclo antes da remoção. Preferências persistem. Somente o Ghost usa keepLast.

Only matching identities compete. Connected BlueZ with a valid byte wins over UPower. Disconnect hides the mirror. Missing or invalid telemetry allows fallback. Multiple valid objects with the same address in one source invalidate that source for the ID independent of reply order. For native USB, a valid peripheral UPower entry on the exact HID instance can replace the next scheduled query if its integer level, charge state and timestamp are usable (age under 10 s). Otherwise prefer native. Initial asynchronous enumeration can complete after the first poll. No automatic merge across Bluetooth and USB.

Só identidades correspondentes competem. BlueZ conectado com byte válido prevalece sobre UPower. Desconexão oculta o espelho. Telemetria ausente ou inválida permite alternativa. Vários objetos válidos com mesmo endereço na mesma fonte invalidam essa fonte para o ID independentemente da ordem das respostas. Em USB, uma entrada UPower de periférico na instância HID exata pode substituir a próxima consulta se houver nível inteiro, estado de carga e horário válido com menos de 10 s. Nos demais casos prevalece o nativo. A enumeração assíncrona inicial pode terminar após a primeira consulta. Sem fusão automática entre Bluetooth e USB.

## M16.3.4 · Independent entries / Entradas independentes

Supersedes the M16.3.1 proposal. Each available component is a normal v1 entry with optional string fields `ParentId` (existing hashed Bluetooth ID) and `Component` (`left`, `right`, `case`). Its key is `ParentId/Component`. Each has its own name, customization, thresholds and panel selection. No synthetic parent is required. A current child suppresses the matching scalar to avoid double display. If none is current, the standard BlueZ then UPower fallback applies. Unrelated scalars remain independent.

Require one connected BlueZ identity and an exact podsd object path/address match, Connected, Ready and BatterySource=aacp. Accept integer 0–100 and independent boolean charging flags. Missing charge is unknown. A missing bud disappears immediately on the next accepted snapshot. A non-live case requires a valid source timestamp less than 60 s old. It has only LastPercent, monotonic LastValidMs and unknown charge. Expiry, owner loss and disconnection invalidate readings. No extension via keepLast. Only current samples can cross low/critical bands. Reset after gaps and suppress initial alerts. No inferred full or component disconnect alerts. Settings persist identity only, including a case first seen as stale.

Substitui a proposta M16.3.1. Cada componente disponível é uma entrada v1 comum com campos opcionais de texto `ParentId` (ID Bluetooth com hash) e `Component` (`left`, `right`, `case`). A chave é `ParentId/Component`. Nome, personalização, limites e seleção no painel são independentes. Dispensa pai sintético. Um componente atual oculta o nível global correspondente para evitar duplicação. Sem componentes atuais, vale a prioridade BlueZ e depois UPower. Demais níveis independentes são preservados.

Exigir uma identidade conectada no BlueZ, caminho e endereço exatos no podsd, Connected, Ready e BatterySource=aacp. Aceitar inteiros 0–100 e indicadores booleanos de carga independentes. Carga ausente é desconhecida. Fone ausente desaparece no próximo conjunto aceito. Estojo sem dado atual exige horário válido da fonte com menos de 60 s. Só tem LastPercent, LastValidMs monotônico e carga desconhecida. Expiração, perda do serviço e desconexão invalidam dados. Sem extensão pelo keepLast. Só amostras atuais podem cruzar limites de bateria baixa ou crítica. Reiniciar após lacunas e silenciar a primeira leitura. Sem inferir carga completa ou alertar desconexão de componentes. Preferências registram só a identidade, inclusive do estojo visto inicialmente com dado antigo.

## M16.3.4.1 · Presentation preferences / Preferências de apresentação

Devices and signals remain v1. SettingsJson may include a row keyed by ParentId for naming, icon, ordering and disconnected visibility. This row does not establish a reading. The component keys retain colors, thresholds, alert policy and visibility. The UI groups after validation. Group names and local numbering have no effect on identity.

Devices e sinais permanecem v1. SettingsJson pode incluir entrada com chave ParentId para nome, ícone, ordem e visibilidade sem conexão. Essa entrada não estabelece uma leitura. As chaves individuais mantêm cores, limites, alertas e visibilidade. A interface agrupa após validação. Nomes dos conjuntos e numeração local não afetam a identidade.

## M16.3.5.1 · Additional scalar sources / Fontes escalares adicionais

Same v1 fields and settings format. Keys use the first 128 bits of SHA-256. Bluetooth retains bt: and the normalized address. HID++ USB uses hidpp: and the serial, PlayStation USB uses ps: and the controller address, OpenRazer uses razer: and its serial. These are local identifiers, not credentials. Neither raw serial nor path is published as the ID. Keep Transport=system when the actual connection is unknown.

Connected BlueZ with a valid level wins, then UPower, then a matching kernel or OpenRazer fallback. Explicit BlueZ disconnect hides its mirrors. Current podsd parts still suppress the scalar. Correlate through verified NativePath, a Bluetooth address or exact vendor and serial evidence. Never match labels. If an older upower: preference exists for a matched non-Bluetooth path and no stronger preference exists, reuse its key for that session. Without the mapping at startup, a different key can appear. Missing identity can prevent deduplication. No merging across USB and Bluetooth by model.

Mesmos campos v1 e formato de preferências. Chaves usam os primeiros 128 bits de SHA-256. Bluetooth mantém bt: e endereço normalizado. HID++ USB usa hidpp: e série, PlayStation USB usa ps: e endereço do controle, OpenRazer usa razer: e série. São identificadores locais, sem valor de autenticação. A chave não publica série nem caminho bruto. Manter Transport=system se o enlace real for desconhecido.

Prevalece BlueZ conectado com nível válido, depois UPower e então a alternativa correspondente do kernel ou OpenRazer. Desconexão explícita no BlueZ oculta espelhos. Partes atuais do podsd continuam suprimindo o nível global. Correlacionar por NativePath verificado, endereço Bluetooth ou fabricante e série exatos. Nunca unir por nome. Se existir preferência upower: antiga para o caminho correspondente fora do Bluetooth e nenhuma preferência mais forte, reutilizar a chave naquela sessão. Sem a associação na partida, pode surgir outra chave. Falta de identidade pode impedir deduplicação. Sem fusão USB e Bluetooth por modelo.

## M16.3.5.2 · Headsets

Same v1, Kind=headset, Transport=wireless, Experimental=true. New native and cached headset IDs share the USB serial or port key. A matching recent UPower level can replace the next headset poll even without a charging flag. An explicit UPower full state is preserved. Unknown charge stays unknown. After a gap, baseline the next valid level before threshold alerts. Ghost alone can extend timeout retention.

Mesma v1, Kind=headset, Transport=wireless, Experimental=true. Novos headsets nativos e em cache usam a mesma chave USB por série ou porta. Um nível recente do UPower na mesma instância pode substituir a próxima consulta mesmo sem informação de carga. Preserva-se carga completa explícita do UPower. Carga desconhecida continua desconhecida. Após lacuna, usar a próxima leitura válida como base antes de alertar por limites. Só o Ghost pode estender a retenção em timeout.

## M16.3.5.3 · Mice and keyboards / Mouses e teclados

Same v1. Classified input sources publish Experimental=true and Kind=mouse or keyboard. HID++ preserves hidpp: or bt: identities. For a single matching cable/WPID pair with the same serial the kernel fallback prefers USB. OpenRazer keeps razer: across recognized transport changes. A topology event invalidates pending replies, even if the path is reused. Keychron appends the reported model PID to the USB unit key and keeps the receiver separate from the cable. The driver cache cannot distinguish two identical mice successively paired to one receiver.

New CompX profiles use the USB unit key. With a nonempty matching serial, f508/f509 share 3554:f507, f57d shares 3554:f57c, f58c shares 3554:f58a and 373b:1085 shares 3554:f58f. Prefer the cable for one matching pair. Without serials keep the transport-specific keys. As for the new headsets, a recent integer UPower mirror on the exact instance can supply the level without a known charge. Reset the alert baseline after gaps and experimental input transport changes, except for the existing Ghost policy. No new settings fields.

Mesma v1. Fontes de entrada classificadas publicam Experimental=true e Kind=mouse ou keyboard. HID++ preserva identidades hidpp: ou bt:. Para um único par cabo/WPID correspondente com série igual, o cache do kernel prioriza USB. OpenRazer preserva razer: entre transportes reconhecidos. Um evento de topologia invalida respostas pendentes, mesmo com reúso do caminho. Keychron acrescenta o PID do modelo informado à chave USB e separa receptor e cabo. O cache do driver não distingue dois mouses iguais pareados sucessivamente ao mesmo receptor.

Novos perfis CompX usam a chave USB da unidade. Com série não vazia coincidente, f508/f509 compartilham 3554:f507, f57d usa 3554:f57c, f58c usa 3554:f58a e 373b:1085 usa 3554:f58f. Priorizar cabo para um único par correspondente. Sem série manter chaves por transporte. Assim como nos novos headsets, um espelho UPower recente com porcentagem inteira na instância exata pode fornecer nível sem estado de carga conhecido. Reiniciar a referência dos alertas após lacunas e trocas de transporte das entradas experimentais, preservando a política do Ghost. Nenhum campo novo de configuração.
