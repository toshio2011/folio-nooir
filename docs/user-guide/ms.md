# Folio Nooir 1.6.8 — Panduan Pengguna (Bahasa Melayu)

**Panduan calon dalaman · 2 Januari 2027 · Bukan pengumuman keluaran atau kebenaran untuk flash firmware.**

Panduan ini diselaraskan dengan calon kejuruteraan 1.6.8 semasa. Bukti simulator dan emulator dilabel berasingan dan tidak membuktikan penerimaan fizikal. Katalog sumber produksi, trust Plugin Hub, relay Sync hos, trust OTA dan pemasangan setiap model masih dikawal. Rujuk [ledger penyiapan](../integration/FOLIO_NOOIR_1.6.8_COMPLETION_LEDGER.md) untuk bukti dan pemilik tindakan. Galeri SDL2 semasa daripada sumber tepat (541 imej) dan ZIP tangkap layar sahaja disimpan dalam PR arkib peribadi [#4](https://github.com/toshio2011/nooir-artifact-archive/pull/4); buka `gallery.html` daripada ZIP calon dalaman untuk melihatnya secara setempat. Tangkap layar ialah bukti simulator hos, bukan bukti aliran produksi atau penerimaan fizikal.

Folio Nooir ialah firmware e-reader yang mengutamakan pengalaman membaca dan pengurusan rak buku. Susun koleksi, sesuaikan paparan bacaan dan terus membaca tanpa sambungan Internet. Panduan ini menerangkan fungsi 1.6.7 yang dikekalkan serta calon 1.6.8 semasa. Penerangan tidak membuktikan penerimaan fizikal atau ketersediaan perkhidmatan produksi; ledger penyiapan merekodkan bukti setiap fungsi.

[English](en.md) · [Indeks dan senarai semak panduan](README.md) · [README rasmi semasa](../../README.md)

## 1. Mula dengan selamat

Sasaran pembangunan 1.6.8 ialah XTEINK X3, Original X4, X4 Classic, X4 Pro dan BOOX Picco. Sasaran pembangunan tidak bermaksud firmware sudah diluluskan untuk dipasang. Keluaran rasmi 1.6.7 adalah untuk Original X4 sahaja.

| Model | Kawalan yang disasarkan | Status pemasangan 1.6.8 |
| --- | --- | --- |
| XTEINK X3 | Butang fizikal; keserasian byte-mode dikekalkan | Bukti binaan/simulator ada; penerimaan fizikal masih menunggu |
| XTEINK Original X4 | Butang fizikal | Bukti binaan, QEMU dan simulator ada; penerimaan fizikal masih menunggu |
| XTEINK X4 Classic | Butang fizikal; tiada sensor tilt | Bukti firmware/SDL2 ada; penerimaan fizikal masih menunggu |
| XTEINK X4 Pro | Butang fizikal dan skrin sentuh | Bukti firmware/simulator ada; penerimaan fizikal masih menunggu |
| BOOX Picco | Butang fizikal, skrin sentuh, tilt dan suis fungsi | Bukti firmware/QEMU/SDL2 ada; penerimaan fizikal masih menunggu |

Sebelum mengemas kini:

1. Pastikan model dan versi perkakasan yang tepat. Peranti yang kelihatan serupa tidak semestinya menggunakan firmware yang sama.
2. Buat salinan sandaran seluruh kad SD termasuk folder tersembunyi. Simpan firmware yang diketahui berfungsi dan kaedah pemulihan yang sah untuk peranti sendiri. Salinan buku sahaja tidak mencukupi.
3. Tunggu fail firmware yang diluluskan untuk model tersebut, bersama checksum, jenis imej dan arahan pemasangan/pemulihan. Jangan gunakan fail BIN, alamat flash atau prosedur untuk model lain.
4. Pastikan kuasa mencukupi dan sambungan stabil. Berhenti sekiranya identiti peranti, checksum atau syarat pemulihan tidak sepadan.
5. Selepas kemas kini yang diluluskan, uji proses mula hidup, kawalan, storan dan sebuah buku sebelum menggunakan peranti seperti biasa.

**Menunggu pengesahan:** fail firmware, prosedur flash/kemas kini setiap model, versi perkakasan disokong, pemulihan dan batasan. Panduan ini sengaja tidak menyertakan alamat flash eksperimen atau arahan memadam cip. Rujuk [keluaran rasmi](https://github.com/toshio2011/folio-nooir/releases) dan [syarat penerimaan dalaman](../integration/FOLIO_NOOIR_1.6.8_UNIFIED_INTEGRATION.md). Firmware yang berjaya dikompil belum semestinya selamat untuk dipasang.

## 2. Kenali kawalan peranti

Pada peranti berbutang, ikut petunjuk navigasi pada skrin untuk memilih, mengesahkan, kembali, menukar halaman dan membuka tindakan. Tekan sekejap dan tekan lama mungkin mempunyai fungsi berbeza. Pemetaan butang dan tindakan butang kuasa boleh disesuaikan jika disokong.

Pada model berskrin sentuh, ketik pilihan dan gunakan gerak isyarat yang disokong bersama butang fizikal. Jangan anggap semua model mempunyai skrin sentuh, lampu hadapan atau kawalan condong.

Gunakan menu tindakan Reader untuk tindakan buku, tetapan pantas untuk melaraskan bacaan dan skrin Settings penuh untuk tetapan lain.

Tindakan Reader dan menu dikongsi; kawalan bergantung pada model. X3, Original X4 dan Classic menggunakan butang sahaja; Pro mempunyai sentuhan; Picco mempunyai sentuhan, tilt dan suis fungsi. Classic tidak menyokong tilt. Respons sebenar, lampu hadapan, pelepasan input dan pemulihan masih memerlukan penerimaan fizikal.

## 3. Masukkan dan susun buku

Salin buku yang diperoleh secara sah ke kad SD. Anda boleh menyusunnya dalam folder. Selepas kad dipasang dengan selamat, buka **Library**, cari fail dan buka buku tersebut. Gunakan **Recent** untuk menyambung bacaan. Buku yang mencapai 100% boleh dipindahkan ke **Finished** secara automatik.

| Paparan | Kegunaan |
| --- | --- |
| Library | Layari folder/fail dan cari nama fail |
| Recent | Sambung buku yang telah dibuka |
| Finished | Lihat semula buku yang telah selesai |

Gunakan menu konteks (tekan lama pada kawalan yang disokong) untuk melihat butiran buku, mengubah status, menetapkan semula kemajuan dan menyegarkan cache. Mengeluarkan buku daripada rak tidak semestinya memadam fail asal. Baca mesej pengesahan sebelum meneruskan. Untuk koleksi besar, sediakan butiran buku yang belum lengkap apabila sesuai; gunakan **Stop for now** jika tersedia.

| Rujukan: Library | Rujukan: Bacaan EPUB |
| --- | --- |
| ![Library Original X4, calon simulator semasa](https://github.com/toshio2011/nooir-artifact-archive/blob/codex/nooir-1.6.8-native-fonts-20261225/folio-nooir/cross-device/checkpoints/2026-12-27-final-simulator-gallery-a7291d10/screenshots/original-x4-library.png?raw=true) | ![Reader EPUB Original X4, calon simulator semasa](https://github.com/toshio2011/nooir-artifact-archive/blob/codex/nooir-1.6.8-native-fonts-20261225/folio-nooir/cross-device/checkpoints/2026-12-27-final-simulator-gallery-a7291d10/screenshots/original-x4-epub-reader---light.png?raw=true) |

*Tangkap layar semasa datang daripada run SDL2 calon exact-head dan hanya bukti simulator. Semak koleksi 47 imej di PR arkib peribadi [#4](https://github.com/toshio2011/nooir-artifact-archive/pull/4); provenance dan checksum direkodkan di sana.*

## 4. Sesuaikan rak buku

Menu Settings kini mempunyai tujuh pilihan yang berbeza. ID tersimpan dan label semasa ialah Classic (0), Lyra (1), Lyra Extended (2), RoundedRaff (3), Folio Nooir (4), Folio Nooir Lite (5) dan Carousel (6). Folio Nooir dan Folio Lite menyimpan pilihan susun atur Recent/Finished secara berasingan; Carousel tersendiri mengekalkan pilihan 3 atau 5 kulit buku. Alias Carousel/Lite lama dimigrasikan semasa naik taraf: fail lama ID 5 dengan `carouselLayout` tetapi tanpa kedua-dua medan susun atur khusus Lite menjadi Carousel ID 6; fail Lite yang mempunyai sekurang-kurangnya satu medan khusus Lite kekal ID 5. Nilai susun atur tersimpan dikekalkan selepas migrasi dan mula semula.

Tangkap layar berikut ialah imej sebenar simulator SDL2 X4 pada source `21db3d00970dadb0ff9e4969f16a42f13570932d`. Setiap tema menggunakan satu buku sintetik yang sama. Ini rujukan simulator, bukan penerimaan panel e-paper fizikal.

| ID tersimpan | Tema | Tangkap layar simulator |
| ---: | --- | --- |
| 0 | Classic | ![Tema Classic](../development/screenshot-gallery/folio-nooir-1.6.8/themes/classic.png) |
| 1 | Lyra | ![Tema Lyra](../development/screenshot-gallery/folio-nooir-1.6.8/themes/lyra.png) |
| 2 | Lyra Extended | ![Tema Lyra Extended](../development/screenshot-gallery/folio-nooir-1.6.8/themes/lyra-extended.png) |
| 3 | RoundedRaff | ![Tema RoundedRaff](../development/screenshot-gallery/folio-nooir-1.6.8/themes/roundedraff.png) |
| 4 | Folio Nooir | ![Tema Folio Nooir](../development/screenshot-gallery/folio-nooir-1.6.8/themes/folio-nooir.png) |
| 5 | Folio Nooir Lite | ![Tema Folio Nooir Lite](../development/screenshot-gallery/folio-nooir-1.6.8/themes/folio-lite.png) |
| 6 | Carousel | ![Tema Carousel](../development/screenshot-gallery/folio-nooir-1.6.8/themes/carousel.png) |

Lima gaya hiasan Spine dan empat gaya kemasan telah dilaksanakan dalam calon ini. Ujian geometri Spine sedia ada lulus 35/35. Galeri semasa menunjukkan beberapa keadaan tema, bukan semua gabungan hiasan/kemasan; mutu paparan e-paper dan penyegaran fizikal belum diterima.

## 5. Baca buku dan manga

| Format | Jenis kandungan | Kawalan biasa |
| --- | --- | --- |
| EPUB | Buku teks yang boleh disusun semula | Fon, jarak, isi kandungan, penanda buku, nota kaki |
| TXT | Teks biasa | Fon, jarak, navigasi |
| XTC | Halaman imej 1-bit | Muat halaman, nombor/peratus halaman, arah bacaan |
| XTCH | Halaman imej kelabu 2-bit | Muat halaman, nombor/peratus halaman, arah bacaan |
| CBZ | Arkib imej komik/manga | Fit Width/Page, landskap, zum, gerakan imej, LTR/RTL |

Kawalan bergantung pada format. Gaya teks tidak mengubah teks yang telah menjadi imej. CBZ ialah reader sedia ada; imej besar mungkin mengambil masa untuk dinyahkod. Gunakan Fit Width untuk manga biasa dan pilih RTL jika sesuai. PDF dan FB2 tidak dibaca secara langsung; penukaran format ialah proses berasingan. Fail `.md` masih diterima melalui reader teks biasa; sintaks Markdown tidak dirender.

![Reader CBZ Original X4, simulator terdahulu](../development/screenshot-gallery/folio-nooir-1.6.8/X4/reader_CBZ_page1.png)

*Rujukan pembangunan: sumber 89c76b5, CBZ sintetik. Tangkap layar akhir belum tersedia.*

## 6. Jadikan bacaan lebih selesa

Dalam tetapan Reader, pilih keluarga fon, saiz, margin, jarak baris/perkataan/aksara, penjajaran, kegelapan teks, pemenggalan kata (hyphenation), gaya asal EPUB dan Dark Mode mengikut format. Gunakan tetapan lalai untuk kebanyakan buku, tetapan setiap buku apabila perlu dan preset bernama jika disokong. Perubahan tipografi boleh menyebabkan halaman disusun semula; ini normal.

Susun atur bar status serta kawalan paparan atas/bawah telah dilaksanakan, termasuk model slot dan penyimpanan bersama. Ujian host dan beberapa tangkap layar simulator tersedia; semua gabungan peranti dan rupa pada panel fizikal belum diterima. Tetapan Reader tidak mengubah fail buku asal.

Preset Reader dan pilihan setiap buku telah dilaksanakan. Laluan fon native berskala 8–22 pt disokong oleh adapter S3/Picco; C3 kekal menggunakan saiz bitmap yang serasi. QEMU firmware Picco menguji empat gaya fon pada 8, 14 dan 22 pt serta pemulihan keluarga/saiz selepas mula semula. Ini bukan penerimaan paparan fizikal Pro/Classic. Migrasi pilihan lama C3 12/14/16/18 pt masih perlu ikut ujian sedia ada.

## 7. Fon, bahasa dan pemenggalan kata

Gunakan fon yang mengandungi aksara bagi bahasa yang dibaca. Fon bitmap sedia ada menggunakan fail `.cpfont` di `/.fonts/<keluarga>/` (disarankan) atau `/fonts/<keluarga>/`. Kedua-dua lokasi disokong; folder tersembunyi diutamakan jika nama bertindih. Simpan fail gaya yang sepadan bersama. Saiz fon Reader berbeza daripada saiz fon antara muka. Paparan CJK memerlukan fon dan saiz yang mempunyai aksara sesuai. Rujuk [panduan fon SD dan penukaran fon](../sd-card-fonts.md).

Keluarga fon native menggunakan staging SD setempat dan renderer sedia ada; profil yang menyokongnya menyediakan chooser bersama dan pilihan setiap buku. Fon bitmap kekal tersedia melalui pakej `.cpfont`. Laluan sumber jauh bertandatangan masih dikawal kerana katalog stabil produksi belum diterbitkan. QEMU Picco menguji Lexend Deca, Bitter dan Noto Serif yang dipasang pada 8/14/22 pt dengan empat gaya dan fallback luar talian; bukti binaan/simulator Pro/Classic bukan penerimaan fizikal. C3 kekal menggunakan bitmap serasi. Jangan anggap fon berubah-ubah, koleksi atau fail sembarang disokong.

Pek bahasa menterjemah antara muka, manakala pek hyphenation membantu pemenggalan kata. Kedua-duanya tidak menterjemah buku atau menggantikan aksara yang tiada dalam fon. Kontrak pembangunan C3 mengekalkan bahasa Inggeris terbina dalam. Pek YAML bahasa yang serasi menggunakan `/.crossink/languages/<code>.yaml` dan pek CPHY menggunakan `/.crossink/hyphenation/hyph-<code>.cphyph`. Ikut arahan pakej yang diluluskan dan semak keserasian peranti. Terjemahan yang hilang atau tidak sah menggunakan bahasa Inggeris; pola hyphenation pilihan yang tiada menggunakan kaedah asas yang disokong.

Pengurus dan pemasang disahkan sedia ada meliputi bahasa, hyphenation, fon bitmap, kamus dan fon native, dengan had mengikut keupayaan model. Pemasangan SD setempat masih tersedia. Cabang produksi semasa menyatakan tiada katalog stabil diterbitkan; calon fon native belum ditandatangani dan inventori belum mengandungi StarDict yang diluluskan untuk diedarkan. Pemasangan jauh kekal dinyahaktifkan sehingga kepercayaan dan penyediaan katalog diluluskan pemilik. Jangan anggap pakej ujian atau tangkap layar sebagai muat turun produksi. Rujuk [prosedur pendaftaran sumber](../integration/PRODUCTION_RESOURCE_ENROLLMENT.md) dan [ledger penyiapan](../integration/FOLIO_NOOIR_1.6.8_COMPLETION_LEDGER.md).

### Al-Quran dan buku pelbagai bahasa

Gunakan EPUB dengan pengekodan yang betul serta fon yang mempunyai aksara Arab yang sesuai. Periksa sambungan huruf, arah kanan-ke-kiri, baris (harakat), nombor ayat dan simbol. Jangan bergantung pada paparan yang menggugurkan atau mengalihkan tanda bacaan. Jika paparan Al-Quran tidak tepat, hentikan penggunaannya untuk tilawah, bandingkan dengan naskhah yang dipercayai dan laporkan buku, model, fon, halaman serta tetapan. Pada sumber simulator `21db3d00970dadb0ff9e4969f16a42f13570932d`, ketiga-tiga EPUB asal melengkapkan sepuluh pertukaran halaman dan pemulihan halaman sebelumnya. Sebanyak 118 piksel yang berubah pada Holy Quran hanya pada anggaran sementara di footer (`0/46` berbanding `0/51`); badan halaman, kedudukan glif, bentuk RTL, harakat dan simbol ayat tidak berubah. Dua fixture lain pulih dengan sifar piksel berbeza. Ini bukti simulator hos SDL2, bukan QEMU firmware atau penerimaan panel fizikal; lihat [ledger](../integration/FOLIO_NOOIR_1.6.8_COMPLETION_LEDGER.md) untuk hash dan rekod fixture.

## 8. Gunakan kamus tanpa Internet

Enjin kamus sedia ada menyokong StarDict. Letakkan satu kamus yang serasi dalam setiap folder, contohnya:

```text
/dictionaries/example/example.idx
/dictionaries/example/example.dict.dz
/dictionaries/example/example.ifo
```

Folder tersembunyi `/.dictionaries/` juga disokong. Fail `.idx` mesti tidak dimampatkan; fail `.dict` atau `.dict.dz` diperlukan dan `.ifo` adalah pilihan. Gunakan nama asas fail yang sepadan.

1. Buka **Settings → Reader → Dictionary** (laluan sedia ada; semak nama akhir).
2. Pilih kamus utama. Jika tiada kamus yang boleh digunakan, pilihan ini mungkin tidak dipaparkan.
3. Dalam EPUB, buka menu Reader dan pilih **Look Up**, atau gunakan pintasan tekan lama yang telah ditetapkan.
4. Pilih perkataan dan sahkan carian. Kembali ke Reader selepas membaca definisi.
5. Penyediaan indeks kali pertama mungkin mengambil masa. Fungsi **Prepare Dictionary Indexes** menyediakan indeks secara terkawal. Fail sampingan `.qidx` boleh dibina semula tanpa mengubah data kamus asal.

Enjin sedia ada boleh beralih kepada sumber lain, memaparkan sumber padanan, menyimpan sejarah carian dan menggunakan tipografi kamus berasingan. Pemasangan StarDict setempat tersedia; katalog awam belum mengandungi kamus muat turun yang diluluskan. Had sedia ada termasuk `.idx.gz` tidak disokong, `.syn` diabaikan, offset indeks 64-bit tidak disokong dan HTML definisi dipaparkan sebagai markup mentah. Rujuk [panduan kamus](../dictionary.md).

Tiada pek kamus produksi yang diluluskan buat masa ini. C3 melaporkan calon WordNet 3.0 dengan digest `535bb880828861fbcf929892dfd0a448a2fd8d72c71b1851b9dcf5684eac49f9`, tetapi bait, sumber dan notis lesennya belum tersedia untuk semakan; oleh itu ia belum boleh dipasang atau dimuat turun. Pakej masa hadapan mesti menggunakan koleksi CrossInk/CrossPoint yang serasi dan dibenarkan untuk pengedaran semula, bersama lesen, penghargaan, provenance dan fail StarDict yang disahkan. Jangan pasang arkib yang belum disemak. Ketersediaan kamus bahasa Melayu masih terhad oleh lesen.

## 9. Simpan perjalanan bacaan

Gunakan penanda buku untuk lokasi yang ingin dikunjungi semula, serta clippings/highlights untuk petikan teks. Reading Summary, Calendar dan Statistics memaparkan kemajuan, masa bacaan, sesi, aktiviti harian, streak dan pencapaian. Journal yang disasarkan akan mengatur sejarah bacaan.

Journal, calendar, statistik, anotasi dan rekod bacaan telah dilaksanakan dalam calon ini. Galeri 47 imej merangkumi skrin Journal/Statistics/Calendar Classic, tetapi tidak menunjukkan aliran lengkap edit/buka semula/mula semula anotasi. Sandarkan data sebelum tetapan semula yang memadam. Migrasi penuh dan penggunaan fizikal masih menunggu penerimaan.

## 10. Skrin tidur, kawalan dan sambungan

Mod tidur sedia ada termasuk Light, Dark, Blank, Custom, Cover, Quick Resume, Page Overlay, Cover + Overlay, statistik, kalendar/ringkasan bacaan, petikan dan To-Do.

Untuk gambar tersuai, salin PNG/BMP yang disokong ke `/sleep.png` atau `/sleep.bmp` (BMP diutamakan jika kedua-duanya ada). Gambar rawak boleh disimpan dalam `/.sleep/`. PNG telus untuk overlay boleh menggunakan laluan yang didokumenkan, termasuk `/.sleep/`, `/sleep/` atau nama fail overlay tetap yang disokong. Pilih mod tidur sepadan. Gunakan imej yang sesuai dengan skrin e-ink. Resume Reader on Wake dan Quick Resume ialah tetapan berbeza.

Untuk alat penukar halaman Bluetooth HID, gunakan tetapan Bluetooth dan pemetaan alat kawalan yang serasi. BLE masih beta dan boleh digantung sementara untuk melindungi memori Reader. Uji sambungan semula dan pertukaran halaman; gunakan butang peranti jika alat kawalan tidak tersedia. Lampu hadapan, tilt, pengecasan dan gerak isyarat bergantung pada perkakasan.

Gunakan File Transfer pada peranti untuk menyertai rangkaian dipercayai atau mencipta hotspot. Buka alamat yang dipaparkan pada reader menggunakan telefon/komputer, kemudian muat naik fail atau urus buku melalui fungsi web yang tersedia. Jangan dedahkan antara muka tempatan tanpa pengesahan kepada Internet awam. Tamatkan sesi apabila selesai.

Sync setempat/manual dan kod Nearby sedia ada kekal tersedia. Relay Website masih merupakan fixture pembangunan, bukan perkhidmatan produksi. Jangan anggap keserasian telefon, pemindahan radio antara dua reader, revocation relay atau penyegerakan semua anotasi/fail telah diterima. Kekalkan pemindahan manual sehingga relay diperuntukkan dan diluluskan pemilik.

Nooir Tools dan Nooir Hub ialah projek pendamping. Penukaran dan pemindahan manual tidak sama dengan kawalan langsung peranti. Akses terus melalui laman web hos serta pemasangan sumber jauh baharu belum diaktifkan dalam kontrak keselamatan semasa.

## 11. Plugin Hub dan kemas kini

Plugin Hub mempunyai inventori bertandatangan setempat dan kitar hayat transaksi. Skrip companion yang disahkan boleh menjalankan callback paparan terhad dalam sandbox; ia tidak mendapat akses sewenang-wenangnya kepada peranti atau firmware native. Tiada trust anchor atau inventori produksi diperuntukkan, maka tindakan katalog dalam talian belum tersedia. Skrin baca sahaja dalam galeri bukan bukti aliran companion produksi.

Semak maklumat keluaran rasmi bagi model sendiri. Nama fail firmware umum atau alat dalam pelayar bukan bukti keserasian. OTA mengikut model, nota keluaran dan pemulihan memerlukan arahan akhir yang telah disahkan.

## 12. Penyelesaian masalah

| Masalah | Semakan awal yang selamat |
| --- | --- |
| Buku tiada dalam Library | Semak laluan, kad SD, sambungan fail dan skop carian |
| Aksara hilang | Cuba fon serasi dengan aksara diperlukan; laporkan masalah pembentukan huruf |
| Kamus tidak tersedia | Semak satu kamus setiap folder, nama fail, indeks tidak dimampatkan dan fail definisi |
| Susun atur teks salah | Semak fon, jarak, gaya EPUB dan hyphenation; benarkan penyusunan semula |
| Komik besar/bab pertama lambat | Beri masa untuk pemprosesan dan indeks awal; gunakan sumber serasi yang lebih kecil jika perlu |
| BLE terputus | Semak bateri dan pemetaan alat kawalan; gunakan butang peranti sementara |
| Ghosting | Gunakan tetapan penyegaran skrin yang disokong; laporkan kesan yang berterusan |
| File Transfer tidak berfungsi | Semak rangkaian/hotspot dipercayai dan alamat peranti |
| Peranti gagal dihidupkan selepas kemas kini | Hentikan penulisan firmware; gunakan hanya kaedah pemulihan model yang disahkan atau minta bantuan penyelenggara |

Sertakan model/versi perkakasan, firmware dan sumber jika diketahui, langkah mengulangi masalah, format buku, kaedah input, tema, fon/sumber, log berkaitan dan tangkap layar yang tidak mengandungi maklumat peribadi ketika melapor masalah. Jangan kongsi buku peribadi, kata laluan atau sejarah bacaan tanpa keperluan.

## 13. Penghargaan dan pengesahan keluaran

Folio Nooir dibina berasaskan CrossPoint dan menggunakan kerja upstream yang serasi, termasuk CrossInk/FreeInk jika berkenaan. Pengedaran sumber hendaklah mematuhi lesen dan penghargaan asal. Panduan akhir akan menyertakan pautan keluaran, tangkap layar dan pakej sumber yang telah diluluskan.

PDF dan edisi Website akhir mesti dijana daripada teks English/Bahasa Melayu yang telah diselaraskan ini selepas semakan sumber/arkib, keputusan penyediaan produksi dan penerimaan fizikal. Jangan terbitkan panduan calon dalaman sebagai manual keluaran rasmi.
