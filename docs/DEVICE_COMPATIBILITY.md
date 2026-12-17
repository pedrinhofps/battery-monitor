# Device compatibility / Compatibilidade de dispositivos

<a id="consolidated"></a>
## 1.2.0 · Consolidated status / Situação consolidada

M17.5 preserves the 1.1.1 acquisition code, IDs and permission rules. D200 and D200X are plugin manifest targets. LCD-sized PNG tests and the owner's general visual approval do not establish model-specific physical coverage. The table retains its previous evidence levels.

O M17.5 preserva a aquisição, IDs e regras de acesso da 1.1.1. D200 e D200X são alvos do manifesto. Testes de PNG no tamanho do LCD e a aprovação visual geral do proprietário não comprovam cobertura física por modelo. A tabela mantém os níveis de evidência anteriores.

**P** previous local hardware evidence / evidência física local anterior · **S** synthetic tests / testes sintéticos · **E** experimental · **R** reference only / apenas referência. Counts are identifiers, sometimes shared. A catalog test does not validate every firmware or an entire family. / As contagens são de IDs, às vezes compartilhados. Teste de catálogo não valida todo firmware ou família.

| Devices or source / Dispositivos ou fonte | Status | Requirements and limits / Requisitos e limites |
|---|---|---|
| MCHOSE V9 Pro 2 | P | MC 3837:6011 IF 03, wireless level and sleep / nível sem fio e suspensão. Charging deferred / carga adiada. |
| ATK Ghost Extreme+ | P + E | 373b:12cc rev 0503 RF, 128a rev 0520 USB, IF 01. Intermittent RF timeouts, stale retention optional / timeouts intermitentes, retenção opcional. |
| [ATK / VXE](#m1633--compx) | S + E | 12 enabled V1/V2 IDs including A9 Plus 1115 and 1263 USB / 12 IDs V1/V2 ativos incluindo A9 Plus USB. Exact revision and descriptor gates per table / critérios de revisão e descritor por linha. |
| [BlueZ, UPower, Linux](#m16351--system-sources--fontes-do-sistema) | S | Existing system bus owners or readable driver caches. Includes PlayStation and numeric HID++. No internal battery, UPS or coarse levels. / Serviços ativos no barramento de sistema ou caches legíveis. Inclui PlayStation e HID++ numérico. Exclui bateria interna, UPS e faixas. |
| [AirPods Pro 3](#m1634--airpods-pro-3) | S + E | Single Linux level or grouped left/right/case with connected BlueZ + optional active podsd (0.1.0 contract). / Nível Linux único ou grupo esquerdo/direito/estojo com BlueZ conectado e podsd opcional ativo (contrato 0.1.0). |
| [Headsets](COMPATIBILITY_REVIEW.md) | S + E | 7 HyperX/Arctis HID IDs, IF 03. 20 Arctis/Void driver IDs, 12b6 overlaps. Driver binding decides. / 7 IDs HID HyperX/Arctis, IF 03. 20 IDs de driver Arctis/Void, 12b6 em comum. Vale o driver vinculado. |
| [Mice and keyboards / Mouses e teclados](#inputs) | S + E | HID++ (9 WPID, 3 USB, 6 BTID), optional active OpenRazer (16 IDs, declared methods), Keychron/Lemokey (6, existing driver IF 04), 7 CompX control Output (IF 01). / OpenRazer opcional ativo com métodos declarados, driver Keychron/Lemokey preexistente. |
| Shared or conflicting / Compartilhados ou conflitantes | R | **373b:1216**, 373b:10c9, 3554:f5d5 blocked for native access / bloqueados para acesso nativo. No permission inferred from a family name / sem inferir permissão pelo nome da família. |

**Build and access.** CMake ≥3.20, C++20, pkg-config, HIDAPI hidraw ≥0.14, ≥0.15 for the seven control Output profiles. Qt 6 Core + D-Bus for the service, Quick, Quick Controls 2, SVG and Linguist Tools for desktop builds. Plasma 6 and compatible host Qt for the widget. Optional libudev, otherwise 10 s discovery fallback. No specific BlueZ, UPower or OpenRazer minimum enforced. Require the documented interfaces and data. Services can have their own hardware activity. No activation or installation by Battery Monitor.

**Compilação e acesso.** Versões acima. Serviço com Qt 6 Core e D-Bus, desktop com Quick, Quick Controls 2, SVG e Linguist Tools. Widget com Plasma 6 e Qt compatível do sistema. libudev opcional, descoberta alternativa a cada 10 s. Sem versão mínima imposta para BlueZ, UPower ou OpenRazer. Exigem interfaces e dados documentados. Serviços podem acessar hardware por conta própria. O Battery Monitor não os ativa nem instala.

**udev.** Native access needs read/write on the specific hidraw node. [CMake](../CMakeLists.txt) installs only the three MCHOSE/Ghost rules above. [Experimental files](../packaging/udev/experimental/) for 373b:1017 rev 0218 and 3554:f58f rev 0315 IF 01 stay excluded. No rules for other new profiles. Before packaging, verify the exact revision, driver, descriptor and interface on consenting hardware. Match VID/PID/revision on the USB device, then the interface via a private flag and seat uaccess. No vendor wildcard, input-interface grants or extra access for cache/D-Bus paths.

**udev.** Acesso nativo exige leitura e escrita no hidraw específico. O CMake instala só as três regras MCHOSE/Ghost acima. Arquivos experimentais para 1017 e f58f ficam fora. Sem regras para os demais perfis novos. Antes de empacotar, validar revisão, driver, descritor e interface no hardware autorizado. Conferir VID/PID/revisão no USB e depois a interface por marcador privado e uaccess da sessão. Sem curingas por fabricante, concessão para interfaces de entrada ou acesso extra para cache/D-Bus.

## M16.3.3 · CompX

**E** experimental native profile gated by passive USB matching and write access. **R** evidence only, blocked. No new model was physically tested here. Revisions and interface numbers in hex. **D** means the number is unknown in the reference. Discover the numeric interface through its full descriptor and verify again on the open handle. No rule inferred. **?** means no proven USB revision. Enabled entries with ? require a valid four-digit revision, equality on open and the specified collection. No Bluetooth inference.

**E** perfil nativo experimental condicionado à identificação USB passiva e acesso de escrita. **R** somente evidência, bloqueado. Nenhum novo modelo testado fisicamente aqui. Revisões e interfaces em hexadecimal. **D** indica número desconhecido na fonte. Identificar a interface numérica pelo descritor completo e conferir novamente no handle aberto. Sem inferir regra. **?** significa revisão USB não comprovada. Entradas habilitadas com ? exigem revisão válida de quatro dígitos, igualdade na abertura e coleção especificada. Sem inferência Bluetooth.

| Brand and model / Marca e modelo | VID:PID | Rev | IF | Link / Conexão | Protocol / Protocolo | Evidence / Evidência | State / Estado |
|---|---|---|---|---|---|---|---|
| ATK A9 Plus / NearLink 2,83 | 373b:1115 | ? | D | USB | V1 | A, B | E |
| ATK NearLink shared / compartilhado | 373b:10c9 | ? | D | RF | V1 | A, B | R |
| ATK A9 Plus 2.0 NK 2,13 | 373b:1263 | 0800 | D | USB | V2 | A, B | E |
| ATK A9 Plus 2.0 / 3.0, VXE R1 NK, others / outros | 373b:1216 | 0800 | D | RF | V2 | B, C, D | R |
| ATK A9 Plus NK 2,4 | 373b:1224 | ? | D | USB | V2 | B | R |
| ATK A9 Plus NK 2,26 | 373b:1300 | ? | D | USB | V2 | B | R |
| ATK A9 Plus 3.0 NK 2,34 | 373b:1337 | ? | D | USB | V2 | B | R |
| ATK A9 Plus 3.0 NK 2,40 | 373b:134f | ? | D | USB | V2 | B | R |
| ATK MAD R+ 8K | 373b:1040 | 0215 | D | RF | V1 | E1 | E |
| VXE R1 Pro 1K | 3554:f58a | 0109 | D | RF | V1 | E1 | E |
| VXE R1 Pro 4K | 3554:f505 | 0109 | D | RF | V1 | E1 | E |
| ATK A9 Ultimate | 373b:11b6 | 0303 | D | USB | V1 | F | E |
| ATK A9 Ultimate 8K | 373b:11d9 | 0301 | D | RF | V1 | F | E |
| ATK A9 Pro Max 2.0 | 373b:1264 | 0800 | D | USB | V2 | G | E |
| ATK A9 Pro Max 2.0 8K | 373b:11dc | 0800 | D | RF | V2 | G | E |
| VXE R1 NK 2,8 | 373b:124c | ? | D | USB | V2 | D | E |
| ATK X1 Pro Max | 373b:1017 | 0218 | 01 | USB | V1 | B | E |
| VXE R1 SE+ | 3554:f58f | 0315 | 01 | USB | V1 | B | E |

V1 = FF02:0002, ID 08, 17 B IN/OUT, 04. V2 = FF05:0001, ID 08, 64 B IN/OUT, 07 + 0F. RF = receiver / receptor. [Evidence A–G / Evidências A–G](COMPATIBILITY_REVIEW.md). Receiver names indicate the reference pairing only. Software cannot independently attest the paired mouse. Only 1017 and f58f have new, uninstalled rules in packaging/udev/experimental/. / Os nomes dos receptores indicam apenas o par de referência. O software não confirma sozinho o mouse pareado. Apenas 1017 e f58f têm novas regras sem instalação em packaging/udev/experimental/.

## M16.3.4 · AirPods Pro 3

**Experimental, simulated only.** Standard BlueZ/UPower can supply a single level. Individual left, right and case levels require an already running compatible [podsd](COMPATIBILITY_REVIEW.md) service reporting the connected pair. LibrePods alone is not a verified source for this adapter. In Plasma manual mode select the set or individual batteries. In desktop settings rename and move the set, then select a component for bar color or alerts. L, R and C identify left, right and case. Stale percentages remain plain in the panel, with freshness in details.

**Experimental, apenas simulado.** BlueZ/UPower podem fornecer um nível único. Níveis individuais do fone esquerdo, direito e estojo exigem um serviço [podsd](COMPATIBILITY_REVIEW.md) compatível já ativo informando o conjunto conectado. Só o LibrePods não é fonte verificada para este adaptador. No modo manual do Plasma selecione o conjunto ou as baterias desejadas. Nas configurações do desktop renomeie e mova o conjunto e selecione cada componente para ajustar a cor da barra ou os alertas. E, D e Est identificam esquerdo, direito e estojo. Porcentagens antigas continuam sem prefixo no painel, com atualidade nos detalhes.

## M16.3.5.1 · System sources / Fontes do sistema

All rows below were tested with simulated peripherals. An example family does not guarantee support for any specific model or connection. / Todas as linhas abaixo foram testadas com periféricos simulados. A família de exemplo não garante suporte a um modelo ou conexão específica.

| Source / Fonte | Required evidence / Evidência necessária | Limits / Limites |
|---|---|---|
| BlueZ | Connected Device1 + Battery1 byte 0–100 / Device1 conectado e byte Battery1 de 0 a 100 | Single level, charge unknown / Nível único, carga desconhecida |
| UPower | Present peripheral, PowerSupply false, numeric Percentage / Periférico presente, PowerSupply falso, Percentage numérica | Excludes system, UPS and coarse reports / Exclui sistema, UPS e faixas aproximadas |
| Logitech HID++ | Linux logitech-hidpp-device, Device scope, online, serial, numeric capacity / Driver do kernel, escopo Device, online, série e capacidade numérica | Only supported USB or Bluetooth HID children. No Solaar required. / Apenas filhos HID USB ou Bluetooth compatíveis. Dispensa Solaar. |
| Sony PlayStation | Linux playstation, Device scope, controller address, numeric capacity and valid status / Driver do kernel, escopo Device, endereço do controle, capacidade numérica e estado válido | Reject initial and error placeholders. Estimates are from the driver. / Rejeita valores iniciais e de erro. Estimativas vêm do driver. |
| OpenRazer | Existing org.razer session owner, unique serial, declared getBattery / Serviço de sessão org.razer ativo, série única e getBattery anunciado | Experimental. Optional isCharging. No driver or daemon installed by this app. / Experimental. isCharging opcional. O aplicativo não instala driver nem daemon. |

Do not enable extra permissions for these tests. An invisible device may lack numeric telemetry. Absence alone cannot distinguish a powered-off device from a missing source. [Evidence and releases](COMPATIBILITY_REVIEW.md) · Validation.

Não habilitar permissões adicionais para esses testes. Um aparelho invisível pode não fornecer telemetria numérica. A ausência por si só não distingue aparelho desligado de fonte indisponível. Evidências, versões e validação nos links acima.

<a id="headsets"></a>
## M16.3.5.2 · Wireless headsets / Headsets sem fio

[Model, protocol and source matrix / Matriz de modelos, protocolos e fontes](COMPATIBILITY_REVIEW.md) · Tests / Testes

Experimental, simulated only. Seven native USB IDs across three exchanges. Cloud II HP and III S use separate level and charge requests. Arctis 1/7P/7X uses a single request with unknown charge. Interface 03, hid-generic, verified collection and matching revision required. No new udev grants. Existing read/write access required for native reads. Do not run competing tools. No guarantee across firmware revisions. These profiles were absent in 1.0.2.

Experimental, apenas simulado. Sete IDs USB nativos em três formatos. Cloud II HP e III S usam consultas separadas de nível e carga. Arctis 1/7P/7X usa consulta única, carga desconhecida. Exige interface 03, hid-generic, coleção verificada e revisão coincidente. Sem novas regras udev. Leituras nativas requerem acesso prévio de leitura e escrita. Evitar ferramentas concorrentes. Sem garantia entre firmwares. Esses perfis não existiam na 1.0.2.

The cache fallback covers 20 IDs, including 12b6 also listed for generic HID. Nine SteelSeries and eleven Corsair receivers require an exact USB parent, corresponding hid-steelseries-arctis or hid-corsair-void binding, present device battery and usable status. No direct HID for these drivers. Arctis 1 Xbox charge remains unknown. A cached value can lag the actual radio state. Linux documents potentially inflated Void levels while charging. No correction applied. No new direct Logitech or Razer access.

O cache cobre 20 IDs, incluindo 12b6 também listado no HID genérico. Nove receptores SteelSeries e onze Corsair exigem ancestral USB exato, vínculo correspondente a hid-steelseries-arctis ou hid-corsair-void, bateria de periférico presente e estado válido. Sem HID direto nesses drivers. Carga do Arctis 1 Xbox permanece desconhecida. O cache pode atrasar em relação ao rádio. O Linux documenta possível superestimação no Void durante a carga. Nenhuma correção aplicada. Sem novo acesso direto Logitech ou Razer.

<a id="inputs"></a>
## M16.3.5.3 · Wireless mice and keyboards / Mouses e teclados sem fio

[Models, IDs, evidence and access / Modelos, IDs, evidências e acesso](COMPATIBILITY_REVIEW.md) · Verification / Verificação

HID++ uses the paired child behind a known DJ receiver or the actual wired/BT product. An online numeric supply and valid serial remain necessary. OpenRazer uses declared methods on an existing owner and optional VID/PID metadata at discovery. Unrecognized metadata retains generic service support. Keychron and Lemokey require a pre-existing keychron driver and its single keychron_mouse cache on interface 04. A driver-provided paired model is required for d028. Its cached level can outlive the radio link. None of these paths needs new HID permissions.

HID++ usa o filho pareado de receptor DJ conhecido ou o produto real no cabo/BT. Continuam necessários fonte numérica online e série válida. OpenRazer usa métodos declarados de serviço ativo e metadados opcionais VID/PID na descoberta. Metadados desconhecidos preservam o suporte genérico. Keychron e Lemokey exigem driver keychron já presente e seu único cache keychron_mouse na interface 04. O d028 exige modelo pareado informado pelo driver. O nível em cache pode durar além do enlace de rádio. Nenhuma dessas fontes precisa de nova permissão HID.

Seven CompX V1 profiles reuse the existing 08 04 battery exchange. Only the control Output path in HIDAPI ≥0.15 enables them. Older supported builds retain system adapters. Require hid-generic, IF 01 and a byte-oriented FF02:0002 Application collection with numbered 17-byte Input/Output 08. Reject mixed standard input collections. No access provided. Future packaging, only after physical review, could use the existing two-stage hidraw rule pattern. Match exact VID, PID and observed bcdDevice on the USB device, then IF 01 on the interface with a private match flag and seat uaccess. Never wildcard the vendor or cover the input interfaces. No verified revision for a new rule.

Sete perfis CompX V1 reutilizam a leitura de bateria 08 04. Somente o Output de controle da HIDAPI ≥0.15 os habilita. Builds anteriores compatíveis mantêm os adaptadores do sistema. Exigir hid-generic, IF 01 e coleção Application FF02:0002 com dados em bytes e entrada/saída 08 de 17 bytes. Rejeitar coleções mistas de entrada padrão. Sem conceder acesso. Após revisão física, o empacotamento futuro poderia usar o padrão hidraw existente em duas etapas. Conferir VID, PID e bcdDevice observado no dispositivo USB e depois IF 01 na interface com marcador privado e uaccess da sessão. Sem curingas por fabricante ou acesso às interfaces de entrada. Nenhuma revisão verificada para nova regra.

### Delivered coverage / Cobertura entregue

**Experimental, simulated only.** The counts below refer to identifiers in the development build. A cable, receiver and Bluetooth identity can describe the same product. None establishes compatibility with a whole brand or with every firmware. / **Experimental, apenas simulado.** As contagens indicam identificadores no build de desenvolvimento. Cabo, receptor e Bluetooth podem corresponder ao mesmo produto. Nenhum garante compatibilidade com a marca inteira ou com todo firmware.

| Path / Via | Implemented models / Modelos implementados | Limits / Limites |
|---|---|---|
| HID++ · 9 WPID, 3 USB, 6 BTID | Logitech K780, Craft, MX Keys, G915 TKL, MX Master, Master 2S, Master 3, MX Vertical, PRO X | Child identity or direct product, numeric driver data. Receiver alone never identifies a model. / Identidade do filho ou produto direto, dado numérico do driver. O receptor sozinho nunca identifica o modelo. |
| OpenRazer · 16 VID:PID | Viper Ultimate, DeathAdder V2 Pro and/e V3 Pro, BlackWidow V3 Mini HyperSpeed, V3 Pro, V4 Mini HyperSpeed, V4 TKL HyperSpeed | Session service, unique serial, matching type and product for USB/RF labels. Charge optional. / Serviço de sessão, série única, tipo e produto coerentes para indicar USB/RF. Carga opcional. |
| keychron_mouse · 6 VID:PID | Keychron M5, M6 8K, G4, Lemokey G1, Ultra-Link 8K | One global supply, IF 04, exact driver label. Separate receiver and cable IDs. / Uma fonte global, IF 04, nome exato do driver. IDs separados para receptor e cabo. |
| CompX V1 · 7 VID:PID | Pulsar X2 V2, X2H, X2A, Xlite V3 family / família (3554:f507 USB, f508 RF 1K, f509 RF 4K), Kysona M600 family / família (3554:f57c RF, f57d USB), VXE R1 Pro (3554:f58c USB), VXE R1 SE+ (373b:1085 RF) | Family labels where shared, no paired-model query. Only generic HID on the verified vendor interface. / Nome de família em IDs compartilhados, sem consultar o modelo pareado. Só HID genérico na interface proprietária verificada. |

Linux or daemon caches can lag the device. No direct keyboard command, no installation of drivers, no new udev files. A missing numeric level stays unavailable. The shared 373b:1216 and 373b:10c9 and conflicting 3554:f5d5 remain blocked for native reads. See the [exact transports and evidence](COMPATIBILITY_REVIEW.md).

Caches do Linux ou do serviço podem atrasar em relação ao aparelho. Sem comando direto para teclado, instalação de drivers ou novos arquivos udev. Nível numérico ausente continua indisponível. Os IDs compartilhados 373b:1216 e 373b:10c9 e o conflitante 3554:f5d5 seguem bloqueados para leitura nativa. Transportes exatos e evidências na matriz acima.
