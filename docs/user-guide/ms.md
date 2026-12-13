# Folio Nooir 1.6.8 — Panduan Pengguna (Bahasa Melayu)

**Draf pembangunan · 8 Disember 2026 · Bukan pengumuman keluaran rasmi atau kebenaran untuk flash firmware.**

Folio Nooir ialah firmware e-reader yang mengutamakan pengalaman membaca dan pengurusan rak buku. Susun koleksi, sesuaikan paparan bacaan dan terus membaca tanpa sambungan Internet. Panduan ini menerangkan fungsi sedia ada daripada 1.6.7 serta sasaran 1.6.8. Fungsi yang dinyatakan belum semestinya lulus ujian pada semua peranti. Bahagian bertanda **Menunggu pengesahan** perlu disemak mengikut keluaran akhir.

[English](en.md) · [Indeks dan senarai semak panduan](README.md) · [README rasmi semasa](../../README.md)

## 1. Mula dengan selamat

Sasaran pembangunan 1.6.8 ialah XTEINK X3, Original X4, X4 Classic, X4 Pro dan BOOX Picco. Sasaran pembangunan tidak bermaksud firmware sudah diluluskan untuk dipasang. Keluaran rasmi 1.6.7 adalah untuk Original X4 sahaja.

| Model | Kawalan yang disasarkan | Status pemasangan 1.6.8 |
| --- | --- | --- |
| XTEINK X3 | Butang fizikal; fungsi tambahan mengikut versi perkakasan | Menunggu pengesahan model |
| XTEINK Original X4 | Butang fizikal | Menunggu pengesahan model |
| XTEINK X4 Classic | Butang fizikal | Menunggu pengesahan model |
| XTEINK X4 Pro | Butang fizikal dan skrin sentuh | Menunggu pengesahan model |
| BOOX Picco | Butang fizikal dan skrin sentuh | Menunggu pengesahan model |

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

**Menunggu pengesahan:** rajah butang setiap model, fungsi lalai, tekan lama, gerak isyarat, kunci sentuhan dan nama menu akhir.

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
| ![Library Original X4, simulator terdahulu](../development/screenshot-gallery/folio-nooir-1.6.8/X4/library.png) | ![Reader EPUB Original X4, simulator terdahulu](../development/screenshot-gallery/folio-nooir-1.6.8/X4/reader_EPUB_page1.png) |

*Tangkap layar simulator sebenar pada 5 Disember 2026, sumber 89c76b5, menggunakan buku ujian sintetik. Bukan paparan akhir 1.6.8 atau bukti ujian peranti fizikal. Lihat [galeri dan maklumat sumber](../development/screenshot-gallery/folio-nooir-1.6.8/README.md).*

## 4. Sesuaikan rak buku

Tema sedia ada ialah Classic, Lyra, Lyra 3-Cover, Rounded Raff, Folio Nooir dan Carousel. Folio Nooir Main mengekalkan pengalaman rak buku asal, manakala Folio Lite menyediakan susun atur yang lebih ringan. Recent dan Finished boleh mempunyai susun atur berasingan. Carousel 3/5 kulit buku dan Spine satu/dua/tiga baris bergantung pada tema yang dipilih.

Hiasan tulang buku (Spine), kemasan, ilustrasi kulit buku dan paparan Light/Dark sedang diselaraskan untuk 1.6.8. **Menunggu pengesahan:** empat pilihan hiasan, tiga kemasan, nama tetapan, perbandingan susun atur, semua enam tema dan Folio Lite.

## 5. Baca buku dan manga

| Format | Jenis kandungan | Kawalan biasa |
| --- | --- | --- |
| EPUB | Buku teks yang boleh disusun semula | Fon, jarak, isi kandungan, penanda buku, nota kaki |
| TXT | Teks biasa | Fon, jarak, navigasi |
| XTC | Halaman imej 1-bit | Muat halaman, nombor/peratus halaman, arah bacaan |
| XTCH | Halaman imej kelabu 2-bit | Muat halaman, nombor/peratus halaman, arah bacaan |
| CBZ | Arkib imej komik/manga | Fit Width/Page, landskap, zum, gerakan imej, LTR/RTL |

Kawalan bergantung pada format. Tetapan fon tidak mengubah teks yang sudah menjadi sebahagian daripada imej. Pembaca CBZ masih merupakan fungsi eksperimen sedia ada; imej besar mungkin mengambil masa untuk diproses. Cuba **Fit Width** untuk manga dan pilih RTL apabila sesuai. Gunakan alat penukaran yang serasi bagi format tidak disokong. Bacaan PDF dan FB2 secara langsung belum tersedia; penukaran format ialah fungsi berasingan. Sokongan Markdown sedia ada perlu disemak semula sebelum keluaran.

![Reader CBZ Original X4, simulator terdahulu](../development/screenshot-gallery/folio-nooir-1.6.8/X4/reader_CBZ_page1.png)

*Rujukan pembangunan: sumber 89c76b5, CBZ sintetik. Tangkap layar akhir belum tersedia.*

## 6. Jadikan bacaan lebih selesa

Dalam tetapan Reader, pilih keluarga fon, saiz, margin, jarak baris/perkataan/aksara, penjajaran, kegelapan teks, pemenggalan kata (hyphenation), gaya asal EPUB dan Dark Mode mengikut format. Gunakan tetapan lalai untuk kebanyakan buku, tetapan setiap buku apabila perlu dan preset bernama jika disokong. Perubahan tipografi boleh menyebabkan halaman disusun semula; ini normal.

Bar status boleh memaparkan maklumat bacaan dan peranti yang disokong. Pilihan bar atas/bawah sedang dibangunkan untuk 1.6.8. Tetapan Reader tidak sepatutnya mengubah fail buku asal.

**Menunggu pengesahan:** menu akhir, paparan tetapan pantas dan semua pilihan bar status. Julat sasaran fon berskala ialah 8–22 pt dengan sela 1 pt bagi profil yang menyokongnya. C3 menggunakan saiz bitmap yang benar-benar tersedia dalam keluarga fon. Pilihan lama 12/14/16/18 pt perlu dikekalkan ketika migrasi. Julat baharu belum boleh dianggap tersedia sehingga integrasi disahkan.

## 7. Fon, bahasa dan pemenggalan kata

Gunakan fon yang mengandungi aksara bagi bahasa yang dibaca. Fon bitmap sedia ada menggunakan fail `.cpfont` di `/.fonts/<keluarga>/` (disarankan) atau `/fonts/<keluarga>/`. Kedua-dua lokasi disokong; folder tersembunyi diutamakan jika nama bertindih. Simpan fail gaya yang sepadan bersama. Saiz fon Reader berbeza daripada saiz fon antara muka. Paparan CJK memerlukan fon dan saiz yang mempunyai aksara sesuai. Rujuk [panduan fon SD dan penukaran fon](../sd-card-fonts.md).

Kaedah sedia ada termasuk Manage Fonts, tab Fonts dalam laman web peranti dan salinan manual ke kad SD. **Menunggu pengesahan:** alamat muat turun akhir, format TTF/OTF statik yang disokong, fon terbina dalam EPUB dan keserasian setiap peranti. Jangan anggap semua fail fon, fon berubah-ubah (variable fonts) atau koleksi fon disokong.

Pek bahasa menterjemah antara muka, manakala pek hyphenation membantu pemenggalan kata. Kedua-duanya tidak menterjemah buku atau menggantikan aksara yang tiada dalam fon. Kontrak pembangunan C3 mengekalkan bahasa Inggeris terbina dalam. Pek YAML bahasa yang serasi menggunakan `/.crossink/languages/<code>.yaml` dan pek CPHY menggunakan `/.crossink/hyphenation/hyph-<code>.cphyph`. Ikut arahan pakej yang diluluskan dan semak keserasian peranti. Terjemahan yang hilang atau tidak sah menggunakan bahasa Inggeris; pola hyphenation pilihan yang tiada menggunakan kaedah asas yang disokong.

Koleksi sumber yang disasarkan akan menggunakan repositori Folio Nooir sedia ada: fon, bahasa, hyphenation, kamus dan himpunan luar talian pilihan. **Menunggu pengesahan:** katalog berversi, lesen, checksum, pautan muat turun dan keserasian setiap model. Calon pembangunan C3 dengan 30 pek bahasa dan sembilan pek hyphenation belum ditandatangani atau diterbitkan sebagai katalog rasmi. Pemasangan jauh baharu kekal dinyahaktifkan sehingga keperluan keselamatan dipenuhi. Lihat [kontrak sumber](../integration/FOLIO_NOOIR_RESOURCE_PACK_CONTRACT_2026-12-04.md).

### Pasang pek sumber luar talian yang diluluskan

Pilih pakej yang menyenaraikan model peranti dan versi firmware anda. Sandarkan kad SD dan semak SHA-256 yang diterbitkan sebelum menyalin. Ekstrak ZIP pada komputer terlebih dahulu; jangan salin keseluruhan ZIP ke folder fon atau kamus.

| Sumber | Lokasi pada kad SD | Syarat penting |
| --- | --- | --- |
| Fon bitmap | `/.fonts/Bitter/Bitter_14.cpfont` | CPFONT v4, keluarga dan saiz yang betul; satu fail mengandungi gaya fon |
| Bahasa antara muka | `/.crossink/languages/<kod-huruf-kecil>.yaml` | Serasi dengan sumber bahasa Inggeris dan set kekunci firmware |
| Hyphenation | `/.crossink/hyphenation/hyph-<code>.cphyph` | CPHY v1; kod disokong de, es, fi, fr, it, pl, ru, sv, uk |
| Kamus | `/dictionaries/<nama>/` | Fail IDX tanpa mampatan dan DICT/DICT.DZ dengan nama asas sepadan |

Pada X3 dan Original X4, gunakan fon bitmap pada saiz tersedia; fail TTF/OTF sahaja bukan fon C3. Pada binaan X4 Pro, X4 Classic dan Picco yang menyokong fon natif, sumber TTF/OTF statik yang serasi dan set gaya lengkap boleh menggunakan saiz boleh ubah 8 hingga 22 pt. Sokongan bergantung pada keupayaan firmware sebenar; bukan semua fon atau fon terbenam EPUB diluluskan. Kekalkan nama fail yang ditetapkan oleh pakej. Pendaftaran fon bitmap memilih saiz tersedia, bukan membesarkan bitmap kepada sebarang saiz.

Keluarkan kad dengan selamat, buka semula peranti dan gunakan pengurus sumber berkaitan. Untuk fon, laluan sedia ada ialah **Settings → System → Manage Fonts**; pilih keluarga fon dalam tetapan Reader dan buka buku contoh. Gunakan pengurus bahasa atau hyphenation pada peranti untuk memilih/memasang pek serasi dan ikuti arahan mula semula jika dipaparkan. Jika pengesahan gagal, kekalkan pilihan yang berfungsi atau pilihan terbina dalam. Gunakan nama dan destinasi fail SD yang dinyatakan dalam pakej, bukan menamakan semula fail muat turun sesuka hati.

**Bukti pembangunan (13 Disember 2026):** 30 pek bahasa dan sembilan pek hyphenation dijana semula daripada sumber integrasi. Kesemua 42 calon fon bitmap baharu lulus semakan checksum dan struktur jadual v4 luar talian. Pemasangan belum diluluskan: lesen pengedaran, ujian pemuat/paparan sebenar dan penggunaan memori peranti masih perlu disahkan. Katalog bahasa/hyphenation yang dijana hanya untuk C3 (X3/Original X4, 1.6.8-dev); jangan anggap ia serasi dengan model lain atau 1.6.7. Lihat [bukti semakan sumber](../../resources/catalogs/review/intake-evidence-2026-12-13.md). Pautan muat turun awam belum diluluskan.

### Al-Quran dan buku pelbagai bahasa

Gunakan EPUB dengan pengekodan yang betul serta fon yang mempunyai aksara Arab yang sesuai. Periksa sambungan huruf, arah kanan-ke-kiri, baris (harakat), nombor ayat dan simbol. Jangan bergantung pada paparan yang menggugurkan atau mengalihkan tanda bacaan. Jika paparan Al-Quran tidak tepat, hentikan penggunaannya untuk tilawah, bandingkan dengan naskhah yang dipercayai dan laporkan buku, model, fon, halaman serta tetapan. Ketiga-tiga EPUB Al-Quran sedia ada ialah kes ujian regresi wajib sebelum keluaran stabil, bukan bukti calon semasa sudah lulus.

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

Enjin sedia ada boleh mencari kamus lain jika tiada padanan, memaparkan sumber, menyimpan sejarah dan menggunakan tetapan fon kamus berasingan. Batasan semasa termasuk `.idx.gz` tidak disokong, fail sinonim `.syn` diabaikan, indeks 64-bit tidak disokong dan HTML definisi dipaparkan sebagai markup mentah. Lihat [panduan kamus](../dictionary.md).

**Menunggu pengesahan:** pek kamus Nooir akan menggunakan koleksi CrossInk/CrossPoint yang serasi dan mempunyai kebenaran pengedaran semula. Koleksi baharu ditangguhkan. Jangan pasang arkib yang belum disahkan atau anggap semua kamus upstream serasi.

## 9. Simpan perjalanan bacaan

Gunakan penanda buku untuk lokasi yang ingin dikunjungi semula, serta clippings/highlights untuk petikan teks. Reading Summary, Calendar dan Statistics memaparkan kemajuan, masa bacaan, sesi, aktiviti harian, streak dan pencapaian. Journal yang disasarkan akan mengatur sejarah bacaan.

Buat sandaran sebelum menetapkan semula data. Memadam cache sebuah buku tidak sama dengan memadam sejarah bacaan atau fail buku. Baca mesej pengesahan. **Menunggu pengesahan:** Journal, anotasi, tingkah laku reset, tangkap layar dan migrasi data akhir.

## 10. Skrin tidur, kawalan dan sambungan

Mod tidur sedia ada termasuk Light, Dark, Blank, Custom, Cover, Quick Resume, Page Overlay, Cover + Overlay, statistik, kalendar/ringkasan bacaan, petikan dan To-Do.

Untuk gambar tersuai, salin PNG/BMP yang disokong ke `/sleep.png` atau `/sleep.bmp` (BMP diutamakan jika kedua-duanya ada). Gambar rawak boleh disimpan dalam `/.sleep/`. PNG telus untuk overlay boleh menggunakan laluan yang didokumenkan, termasuk `/.sleep/`, `/sleep/` atau nama fail overlay tetap yang disokong. Pilih mod tidur sepadan. Gunakan imej yang sesuai dengan skrin e-ink. Resume Reader on Wake dan Quick Resume ialah tetapan berbeza.

Untuk alat penukar halaman Bluetooth HID, gunakan tetapan Bluetooth dan pemetaan alat kawalan yang serasi. BLE masih beta dan boleh digantung sementara untuk melindungi memori Reader. Uji sambungan semula dan pertukaran halaman; gunakan butang peranti jika alat kawalan tidak tersedia. Lampu hadapan, tilt, pengecasan dan gerak isyarat bergantung pada perkakasan.

Gunakan File Transfer pada peranti untuk menyertai rangkaian dipercayai atau mencipta hotspot. Buka alamat yang dipaparkan pada reader menggunakan telefon/komputer, kemudian muat naik fail atau urus buku melalui fungsi web yang tersedia. Jangan dedahkan antara muka tempatan tanpa pengesahan kepada Internet awam. Tamatkan sesi apabila selesai.

Fungsi kemajuan KOReader sedia ada menggunakan pilihan local/remote yang jelas. Pastikan nama fail atau kandungan buku sepadan mengikut kaedah identiti yang ditetapkan. Semak arah penyegerakan sebelum menerima perubahan. CrossPoint Sync serta Nearby transfer/position/stats masih menunggu penerimaan integrasi. Jangan anggap semua anotasi atau fail perpustakaan akan disegerakkan.

Nooir Tools dan Nooir Hub ialah projek pendamping. Penukaran dan pemindahan manual tidak sama dengan kawalan langsung peranti. Akses terus melalui laman web hos serta pemasangan sumber jauh baharu belum diaktifkan dalam kontrak keselamatan semasa.

## 11. Plugin Hub dan kemas kini

Skop Plugin Hub yang disasarkan ialah paparan metadata tempatan secara baca sahaja dengan status Unverified. Ini bukan kebenaran untuk menjalankan pakej, memasang melalui rangkaian, mengemas kini atau membuang plugin. Laluan Settings dan ketersediaan akhir masih menunggu penerimaan.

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

**Status draf:** [Indeks dan senarai semak tangkap layar](README.md). Versi PDF dan laman web hendaklah menggunakan sumber English/Bahasa Melayu yang telah disahkan, bukan salinan berasingan yang lapuk.
