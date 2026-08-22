# Animasyon MCP tezgâhı

Unreal editörü açıkken `localhost:8000/mcp` üzerinden sürülen yardımcı betikler.
Ayrıntılar: `../../YURUYUS_ANIMASYONU_NOTU.md`

| Dosya | Ne yapar |
|---|---|
| `ue.sh <toolset> <tool> '<json>'` | tek MCP çağrısı |
| `multi.sh` | stdin'den `toolset\|tool\|json` satırları, hepsi TEK oturumda |
| `pyrun.sh <script.py>` | betiği **editörün içinde** çalıştırır (ProgrammaticToolset), çıktıyı basar |
| `pyrunc.sh` | aynısı, tek satır (uzun çıktı için) |
| `pyshot.sh <script.py> <klasor>` | aynısı + dönen ekran görüntülerini PNG olarak diske yazar |
| `save_imgs.py`, `montaj.py`, `diff.py` | görüntüyü ayıkla / kontakt sayfası yap / piksel farkı ölç |
| `yuru2.py` | **yürüyüş döngüsünü üretir** (ayarlar dosyanın başında) |
| `build_rig.py` | `CR_Karakter` FK rig'ini sıfırdan kurar |
| `bitir.py` | döngü aralığını 0-23 yapıp AnimSequence'e bake eder + kaydeder |
| `cek_kareler.py` | Sequencer'da 8 kare çekip görüntü döndürür |

Kullanım: bu klasörde `sh pyrun.sh yuru2.py`

**Not:** Control Rig grafiğini betikle kurduktan sonra
`BlueprintTools.compile_blueprint` çağrılmazsa rig kemikleri SÜRMEZ (sessizce hiçbir şey olmaz).
