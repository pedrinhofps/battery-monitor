# Third-party notices / Avisos de terceiros

Battery Monitor © 2026 pedrinhofps. MIT applies to original code, artwork, translations and documentation. Third-party works retain their own terms. / A MIT cobre código, arte, traduções e documentação próprios. Obras de terceiros mantêm seus termos.

| Component / Componente | Use and terms / Uso e termos |
|---|---|
| [mchosectl](https://github.com/emanoelqueiroz/mchosectl/tree/923c3d78720068c47dc8d3586f15aab6cc86623d) | MC reference / Referência MC · © 2026 mchosectl contributors · [MIT](docs/LICENSE-mchosectl.txt) |
| [atk-control](https://github.com/NasirA1991/atk-control/tree/bab2eff53b05de587f35629780fb39c4e9b85413) | CompX reference / Referência CompX · © 2026 Nasir A. and ATK Control contributors · [MIT](docs/LICENSE-atk-control.txt) |
| [HIDAPI](https://github.com/libusb/hidapi) | System hidraw library / Biblioteca hidraw do sistema · © 2009 Alan Ott, Signal 11 Software. Header © 2023 Alan Ott, Signal 11 Software and libusb/hidapi Team · [Original terms / Termos originais](docs/licenses/LICENSE-orig.txt) |
| [Qt 6](https://www.qt.io/development/open-source-lgpl-obligations) | © The Qt Company Ltd. and other contributors, including Kurt Pattyn (WebSockets). System libraries / Bibliotecas do sistema · [LGPLv3](docs/licenses/LGPL-3.0-only.txt) and / e [GPLv3](docs/licenses/GPL-3.0-only.txt) |
| glibc, libudev | System libraries / Bibliotecas do sistema · [LGPL 2.1+](docs/licenses/LGPL-2.1-or-later.txt) |
| GCC, libgcc, libstdc++ | [GPLv3](docs/licenses/GPL-3.0-only.txt) with / com [GCC Runtime Library Exception 3.1](docs/licenses/RUNTIME.LIBRARY.EXCEPTION) |

The service uses Qt Core and D-Bus. The desktop adds Gui, Quick, QML, Controls and SVG. The Plasma bridge uses Qt QML, D-Bus and SVG inside the host. The standalone plugin uses Qt Gui, D-Bus, WebSockets and SVG. Plasma, Kirigami and KCMUtils load from the host. No KDE libraries, Qt binaries, host shim, external providers or reference icon sets are shipped.

The native packages and ZIP use the system shared-library mechanism (LGPLv3 §§3–4 and LGPL 2.1 §6). You may replace libraries with interface-compatible builds and reverse engineer to debug your changes. Use a consistent system stack, restart the client and service or reload the host after replacement. Rebuild against a new ABI. License texts accompany the packages and plugin. Keep them when redistributing.

O serviço usa Qt Core e D-Bus. O desktop acrescenta Gui, Quick, QML, Controls e SVG. A ponte do Plasma usa Qt QML, D-Bus e SVG no processo do host. O plugin separado usa Qt Gui, D-Bus, WebSockets e SVG. Plasma, Kirigami e KCMUtils vêm do sistema. Não distribuímos bibliotecas KDE, binários Qt, adaptador do host, provedores externos ou coleções de ícones das referências.

Os pacotes e o ZIP usam bibliotecas compartilhadas do sistema (LGPLv3 §§3–4 e LGPL 2.1 §6). É permitido substituir bibliotecas por versões de interface compatível e fazer engenharia reversa para depurar modificações. Mantenha a pilha coerente e reinicie os clientes e o serviço ou recarregue o host após a troca. Recompile para outra ABI. Preserve os textos de licença incluídos ao redistribuir.
