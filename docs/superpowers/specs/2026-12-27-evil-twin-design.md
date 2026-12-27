# Design: Evil Twin Mode (bir tugmali, isbot bilan)

**Sana:** 2026-12-27
**Loyiha:** esp32-redpanel (ESP32-S3 Recon Panel)
**Status:** TASDIQLANDI (2026-12-27). Masking: panelда niqoblangan, `.csv` eksportда to'liq.
Avtorizatsiya: foydalanuvchi o'z tarmog'i Mostbyte_IoT'да jonli test qilishni so'radi.

---

## 1. Intent / Why

Red teamer (pentester) avtorizatsiyalangan ish davomida (masalan zavod pentesti)
maqsadli WPA2 WiFi'ni **egallab olish** va buni **mijozga isbotlab berish** uchun
qurilma kerak. Asosiy qiymat — natijaning **inkor qilib bo'lmas dalili**: qaysi
qurilma (MAC), qaysi vaqtda, qanday parol kiritgani, va o'sha parol tarmoqning
**haqiqiy** paroli ekanining **kriptografik tasdig'i**.

Hozirgi proshivkada qismlar bor (deauth, evil-portal, sniffer) lekin ular
**muvofiqlashtirilmagan** va **isbot/tasdiqlash** yo'q. Shu bo'shliqni to'ldiramiz.

## 2. Goals

- Bitta tugmadan ishga tushadigan, bosqichli Evil Twin oqimi.
- Maqsadli AP'dan **WPA handshake** ushlash (dalil + tasdiqlash asosi).
- Bir xil SSID bilan soxta AP + maqsad clientlarini deauth qilib unga haydash.
- Qurbon kiritgan parolni **real vaqtda** ushlangan handshake'ga solishtirib
  TO'G'RI/NOTO'G'RI deb aniqlash (bitta nomzodni offline tekshirish).
- Har bir qurbon bo'yicha **dalil logi**: vaqt, MAC, kiritilgan parol, tasdiq holati.
- Dalilni **eksport**: handshake `.pcap`/`.hccapx`, qurbonlar `.csv`.

## 3. Non-goals

- Lug'at (dictionary) bilan parol crack qilish — ESP32 buni real vaqtda eplamaydi
  (bu PC'da hashcat ishi). Biz faqat **bitta kiritilgan nomzodni** tekshiramiz.
- 5GHz tarmoqlar (ESP32 faqat 2.4GHz).
- WPA3-SAE'ni egallash (handshake mexanizmi boshqacha; bu versiyada WPA2-PSK).
- Qurbonga haqiqiy internet berish (NAT/relay) — kerak emas.

## 4. Anti-goals (muvaffaqiyatsizlik belgilari)

- "TO'G'RI" deb ko'rsatib, aslida tasdiqlanmagan parol — **soxta dalil** bo'ladi.
  Tasdiq faqat haqiqiy handshake bilan mos kelganda beriladi; aks holda
  "tasdiqlanmagan" deb ochiq belgilanadi.
- Boshqaruv panelini butunlay yo'qotib, operator hujumni to'xtata olmay qolishi.

## 5. Constraints (apparat haqiqati)

- **Bitta 2.4GHz radio.** Deauth + soxta AP bir xil **kanalda** ishlab,
  kanal almashtirmasligi kerak (shunda birga ishlaydi — testda tekshirilgan trick).
- **WPA cleartext parolni havoga chiqarmaydi.** Shuning uchun parolni ochiq olish
  faqat captive-portal (web forma) orqali mumkin — "native OS parol oynasi" emas.
  Bu ongli kelishuv (mijoz tomonidan kelishilgan).
- **Handshake ushlash kafolatlanmagan:** kamida M1(ANonce)+M2(SNonce+MIC) kerak;
  deauthdan keyin client qayta ulanishi va biz to'g'ri kanalда sniff qilishimiz shart.
- Capture/sniffer fazasida radio target kanalga o'tadi → boshqaruv ulanishi
  qisqa muddat uziladi (operator kutadi, keyin dalilni ko'radi).

## 6. Approaches (ko'rib chiqilgan yo'llar)

- **A — Sof handshake capture + PC'da crack.** Oddiy, ishonchli, lekin qurilma
  o'zi "to'g'ri/noto'g'ri" demaydi va jonli dalil (kim kiritdi) bermaydi.
- **B — Ochiq evil twin + captive portal + jonli tekshirish.** Parol ochiq keladi,
  qurilma darhol tasdiqlaydi; "native oyna" emas, web oyna.
- **C — A + B birga, bir tugma (TANLANDI).** Handshake capture (dalil + tasdiq
  asosi) + bir xil SSID soxta AP + deauth + portal + jonli tasdiqlash + dalil logi.
  Yagona kelishuv: web oyna (native emas), bu dalilga ta'sir qilmaydi.

**Tanlov: C.** Sababi — faqat C aynan maqsadni (isbotlanadigan natija) to'liq beradi:
handshake = "kira olardim" isboti, jonli tasdiq = "aynan bu haqiqiy parol" isboti.

## 7. Oqim (bosqichlar)

Operator: Recon tab → skan → ro'yxatdan maqsadni tanlaydi (SSID+BSSID+ch) →
**"Evil Twin"** tugmasi. Keyin avtomatik:

1. **CAPTURE:** radio target kanalga o'tadi, promiscuous sniff (EAPOL filtri),
   real AP clientlariga deauth. M1+M2 ushlangunча yoki timeout (masalan 60s) gacha.
   Natija: handshake holati (✓/✗) + saqlangan `.pcap`.
2. **TWIN:** promiscuous o'chadi; **ochiq** soxta AP = cloned SSID, **o'sha kanalda**
   ko'tariladi; real AP BSSID'iga deauth davom etadi (clientlar qaytmasin);
   captive DNS + portal ("WiFi qayta autentifikatsiya" uslubidagi sahifa).
3. **HARVEST:** qurbon soxta AP'ga ulanadi → OS captive-portal sahifani ochadi →
   parol kiritadi (cleartext). Qurilma: PMK=PBKDF2(parol, real_SSID) → PTK (ushlangan
   nonce+MAC) → MIC → ushlangan handshake MIC bilan solishtirish. Dalilga yoziladi:
   vaqt, qurbon MAC, parol, TO'G'RI/NOTO'G'RI/tasdiqlanmagan.
4. **FINISH:** parol TO'G'RI bo'lsa (yoki operator STOP bossa) deauth to'xtaydi,
   boshqaruv AP (recon-panel) tiklanadi → qurbonlar real WiFi'ga qaytadi.

Agar 1-bosqichda handshake ushlanmasa: TWIN baribir ishlaydi, lekin portal paroli
"tasdiqlanmagan" deb belgilanadi (jonli tasdiq o'chiq), handshake'siz.

## 8. Qarorlar (how) va builderga qoldirilgani

**Qaror qilingan (mening tanlovim, aks belgilanmasa):**
- Tasdiqlash usuli: ushlangan handshake'ga offline bitta-nomzod MIC solishtiruvi
  (mbedTLS PBKDF2-HMAC-SHA1 + HMAC-SHA1 MIC). WPA2-PSK (CCMP) birinchi navbatda.
- Fallback tasdiq (ixtiyoriy, keyingi iteratsiya): candidate bilan real AP'ga STA
  sifatida ulanib ko'rish. Hozircha asosiy — handshake usuli.
- Deauth va soxta AP doim **target kanalda** (kanal almashuvi yo'q).
- Dalil saqlash: LittleFS'da `/evidence/<sana>_<ssid>.csv` + handshake `.pcap`.
- Yangi kod modullari: `eviltwin.cpp/.h` (orkestratsiya/bosqich mashinasi),
  `wpa_verify.cpp/.h` (PMK/PTK/MIC), `handshake.cpp/.h` (EAPOL capture + pcap).
  Mavjud `net_raw`, `portal`, `main` ga minimal integratsiya.
- Yangi API: `/api/eviltwin/start?bssid=&ssid=&ch=`, `/stop`, `/status`,
  `/api/eviltwin/evidence`, eksport endpointlari.
- Fw versiya: 0.6.0.

**Builderga/keyinга qoldirilgan (kod paytida hal qilinadi):**
- Portal sahifasining aniq ko'rinishi (native'ga o'xshash "qayta ulanish" dizayni).
- pcap'ga qo'shimcha `.hccapx` eksporti (hashcat uchun) — qo'shimcha qulaylik.
- Timeout va deauth tezligi parametrlari (mantiqiy standartlar bilan).

## 9. HAL QILINADIGAN (operatordan): parolni dalilда ko'rsatish

Kiritilgan parol logда/eksportда:
- **(standart tanlovim)** to'liq saqlanadi, panel UI'da **niqoblangan** ko'rsatiladi
  (`Zav****24!`), to'liq versiya faqat `.csv` eksportда — hisobot nazoratда qolsin.
- yoki hamma joyda to'liq, yoki hamma joyda niqoblangan.

## 10. Avtorizatsiya / axloq

Faqat yozma ruxsat berilgan pentest/lab uchun. Dalil fayllari maxfiy mijoz
ma'lumoti — qurilmada `/api/eviltwin/evidence/clear` bilan tozalash, va topshirishdan
keyin o'chirish tavsiyasi. UI'da "authorized use only" ogohlantirishi saqlanadi.
