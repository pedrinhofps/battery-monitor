# Contributing / Como contribuir

## English

Use an issue to discuss new device commands, permissions, dependencies or architecture first. Include the exact device model, transport, Linux and app versions, and a minimal reproduction. For USB hardware, share only vendor and product IDs and a revision when known. Remove names, addresses, serials, paths and tokens. Report vulnerabilities [privately](SECURITY.md).

Keep the core independent of Qt. Include a simulated regression test, document the evidence level and update both languages. Never run a hardware experiment on someone else’s device or grant broad hidraw access. Submit focused commits in English under the project license and retain upstream credits.

Build from the [README](README.md). Run `python tools/check-public.py` and `bash tools/validate.sh` for Release, Debug, ASan/UBSan, core and TSan. The full local matrix needs Clang, D-Bus utilities, Python with dbus and GObject, KPackage and Kirigami. Check skipped tests and include your environment and failures. [Plugin checks](plugins/taurilanzi/README.md) use a simulated host.

## Português brasileiro

Discuta em uma issue novos comandos, permissões, dependências ou arquitetura antes de implementar. Informe modelo, transporte, versões do Linux e do aplicativo e como reproduzir. Para USB, envie apenas VID, PID e revisão conhecida. Remova nomes, endereços, seriais, caminhos e tokens. Relate vulnerabilidades [em particular](SECURITY.md).

Mantenha o núcleo independente de Qt. Inclua teste de regressão simulado, registre o nível de evidência e atualize os dois idiomas. Não faça experimentos em equipamentos alheios nem libere hidraw de forma ampla. Envie commits focados em inglês sob a licença do projeto e preserve os créditos.

Compile pelo [README](README.pt-BR.md). Execute `python tools/check-public.py` e `bash tools/validate.sh` para Release, Debug, ASan/UBSan, núcleo e TSan. A matriz local completa requer Clang, utilitários D-Bus, Python com dbus e GObject, KPackage e Kirigami. Informe ambiente, testes omitidos e falhas. Os [testes do plugin](plugins/taurilanzi/README.md) simulam o host.
