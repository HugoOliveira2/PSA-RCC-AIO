# PSA RCC AIO

Um ponto de partida em português para entender, estudar e customizar a central **Continental RCC AIO** usada em veículos PSA/Stellantis.

Reuni aqui o **AIO Assist 0.6.1.3**, o mapa do bloco B1 com 312 campos, ferramentas de consulta offline e o que descobri ao adaptar a AIO ao meu C4 Lounge. Também publiquei o módulo CAN que montei para recuperar a temperatura do passageiro e o desembaçador, com firmware híbrido para continuar usando o AIO Assist. Quero tornar esse caminho reproduzível e receber novos testes e correções.

**Estado: experimental.** A presença de um parâmetro no mapa não confirma seu funcionamento em todas as revisões. Identifique a central e salve sua própria leitura antes de qualquer alteração. Escritas exigem alimentação estável e podem deixar a configuração incorreta se interrompidas.

## Baixar e usar no Windows

**[Baixar AIO Assist 0.6.1.3 pronto para uso](https://github.com/HugoOliveira2/PSA-RCC-AIO/releases/download/v0.6.1.3/AIO-Assist-0.6.1.3-publico.zip)** · [Ver a Release](https://github.com/HugoOliveira2/PSA-RCC-AIO/releases/tag/v0.6.1.3)

1. Baixe o ZIP e extraia a pasta inteira.
2. Abra **`Abrir-AIO-Assist.cmd`**, ou execute `src/AIO-Assist-0.6.1.3.exe` diretamente.
3. Para explorar sem conectar ao veículo, abra `examples/leitura-anonimizada.json` na consulta offline.

O programa já está compilado. Requer Windows com **.NET Framework 4.x**; para comunicação com o veículo, requer também a interface Arduino compatível e o sketch **arduino-psa-diag 2.0**. Fontes, mapas e licenças acompanham o pacote. O executável também está disponível separadamente nos arquivos da Release.

## Comece por aqui

1. Leia o [guia inicial](docs/primeiros-passos.md) para entender hardware, identificação e consulta offline.
2. Consulte o [que sabemos e o que falta comprovar](docs/descobertas.md).
3. Explore o [mapa B1](maps/README.md) e o [CSV dos 312 campos](maps/parametros-b1-completo.csv).
4. Veja como [compilar e verificar o AIO Assist](docs/compilar.md).
5. Para propor testes ou registrar um resultado, leia [como contribuir](CONTRIBUTING.md).

## Adaptação ao C4 Lounge: fachada e conectores

Em 30/10/2026, eu estimava a montagem em cerca de 90% funcional: faltavam o ajuste da temperatura do passageiro e o desembaçador. Resolvi essas funções com um Arduino Uno e MCP2515, mantendo a fachada Cactus. Confirmei a **versão híbrida 3.2 funcionando no carro** e registrei separadamente o que validei na bancada e por simulação.

- **[Módulo CAN: montagem, pinout final, descobertas e testes](docs/retrofits/modulo-can-clima.md).**
- [Firmware híbrido 3.2 pronto para Uno](firmware/bin/modulo_c4_hibrido.hex), [fontes](firmware/modulo_c4_hibrido/modulo_c4_hibrido.ino) e [teste de bancada](firmware/bin/teste_montagem_c4.hex). Os `.hex` estão disponíveis diretamente, sem pacote ZIP novo.

- [Fotos, pinout da fachada RT6/AIO e correspondências do chicote](docs/retrofits/fachada-rt6-aio.md).
- [Comparativo dos conectores ca, cb e cc das centrais RT6 e RCC AIO Wave 1](docs/retrofits/conectores-rt6-aio.md), incluindo a variante RT6 Hi-Fi e a mudança de posição dos sinais de vídeo.

Os registros acima descrevem a montagem histórica. A versão atual do módulo é a 6.2.2, incluída na nova Release; consulte o resumo de 10/12 antes de escolher o firmware.

## O que está incluído

| Pasta | Conteúdo |
| --- | --- |
| `src/` | Fontes C# do AIO Assist 0.6.1.3 e script de compilação para Windows/.NET Framework 4.x |
| `src/references/` | Mapa AIO convertido, traduções, mapa NAC e cruzamento AIO/NAC incorporados ao executável |
| `maps/` | YAML de origem, catálogo CSV e convenções de bytes/bits |
| `docs/` | Guia inicial, descobertas, VIN, análise de comunicação e histórico da 0.6.1 |
| `docs/retrofits/` | Resultados da investigação do desembaçador e da iluminação dos pés |
| `examples/` | Leitura histórica com VIN fictício para consulta offline |
| `research/` | Comparações AIO/NAC e resultados das análises de firmware |
| `firmware/` | Módulo atual 6.2.2, versões históricas, `.hex`, monitor, driver local e testes reproduzíveis |
| `tools/` | Conversão reproduzível do mapa e verificação do pacote |
| `LICENSES/` | Licenças e atribuições dos materiais de terceiros |

Baixe o [AIO Assist 0.6.1.3 com fontes e documentação](https://github.com/HugoOliveira2/PSA-RCC-AIO/releases/download/v0.6.1.3/AIO-Assist-0.6.1.3-publico.zip), extraia a pasta inteira e abra `src/AIO-Assist-0.6.1.3.exe`. Os executáveis compilados e seus fontes correspondentes são distribuídos juntos nesse pacote.

## Atualização de 10/12/2026

O [resumo completo das descobertas](docs/resumo-2026-12-10.md) reúne aplicativo, clima, iluminação, menu BSI, estacionamento e TPMS, com datas, evidências e pendências.

- **312 campos B1**: 292 principais e 20 alternativos editáveis experimentalmente. [CSV completo](maps/parametros-b1-completo.csv) e [notas da versão](docs/historico/LEIA-ME-0.6.1.3.txt).
- Cruzamento AIO/NAC: 276 vínculos por nome, 31 candidatos por posição e 5 sem correspondente.
- Resultado relatado no carro: `ODS_TYPE_000=1` com `PARKING_ASSISTANCE=1` exibiu as barras dianteiras na montagem do C4 Lounge.
- **Uno 6.2.2**: [fontes, ligação e instruções](firmware/modulo_c4_final_assist_622/LEIA-ME.txt), [HEX](firmware/bin/modulo_c4_final_assist_622.hex), [pacote completo](https://github.com/HugoOliveira2/PSA-RCC-AIO/releases/download/v0.6.1.3/modulo-c4-final-assist-v6.2.2.zip). A base 6.2.1 foi confirmada no carro; a nova curva PWM aguarda teste físico.
- O menu ambiente ainda pode piscar com um MCP em paralelo. Não há suporte confirmado a TPMS indireto no ESP81 consultado.

Os fontes e os exemplos públicos usam VIN fictício. Os testes locais não comprovam todos os campos no veículo. O AIO Assist edita B1 e não grava VIN, calibração ou firmware RCC.

## Projetos que tornaram este trabalho possível

- [prototux/PSA-RE](https://github.com/prototux/PSA-RE): origem do mapa AIO B1, variantes e documentação CAN.
- [ludwig-v/arduino-psa-diag](https://github.com/ludwig-v/arduino-psa-diag): interface Arduino e protocolo de comunicação.
- [ludwig-v/psa-nac-firmware-reverse-engineering](https://github.com/ludwig-v/psa-nac-firmware-reverse-engineering): mapa NAC e referência para a investigação de firmware.
- [ludwig-v/arduino-psa-nac_rcc_cirocco](https://github.com/ludwig-v/arduino-psa-nac_rcc_cirocco): ferramentas de telecodificação/calibração e calibrações consultadas.
- [ludwig-v/psa-seedkey-algorithm](https://github.com/ludwig-v/psa-seedkey-algorithm): documentação do acesso de segurança.
- [dragouf/PSA-Arduino-NAC-RCC](https://github.com/dragouf/PSA-Arduino-NAC-RCC): ferramenta e fontes examinadas durante a pesquisa.
- [pepelxl/psa_coder](https://github.com/pepelxl/psa_coder): referência de organização dos mapas e comparação de configuração.

Créditos a **Ludwig V / VLud, Bagou91, prototux, dragouf, pepelxl e demais colaboradores**. Veja a [origem de cada material](THIRD_PARTY_NOTICES.md). O projeto é independente e não é um produto oficial desses autores, da Continental ou da PSA/Stellantis.

## Licença

O código próprio e a documentação desta publicação são disponibilizados sob [GPL-3.0](LICENSE). Os materiais do PSA-RE mantêm sua licença Apache-2.0; o mapa NAC mantém GPL-3.0. Atribuições e textos originais estão preservados em [LICENSES](LICENSES/) e [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
