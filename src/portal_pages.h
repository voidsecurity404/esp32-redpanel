// Generic captive-portal templates. Intentionally NOT impersonating any real
// brand — generic "network access" pages for authorized phishing-awareness
// exercises only.
#pragma once
#include <Arduino.h>

// Form posts username as "u" and password as "p" to /portal/submit.
static const char PORTAL_ROUTER[] PROGMEM = R"PG(
<!doctype html><html><head><meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1">
<title>Router Login</title><style>
body{font-family:system-ui,Arial;background:#eef2f7;margin:0;color:#1f2937}
.card{max-width:360px;margin:12vh auto;background:#fff;border-radius:12px;
padding:28px 26px;box-shadow:0 8px 30px #0001}
h2{margin:0 0 4px}.m{color:#6b7280;font-size:13px;margin-bottom:18px}
label{font-size:13px;color:#374151}input{width:100%;padding:11px;margin:6px 0 14px;
border:1px solid #d1d5db;border-radius:8px;font-size:15px;box-sizing:border-box}
button{width:100%;padding:12px;background:#2563eb;color:#fff;border:0;border-radius:8px;
font-size:15px;font-weight:600}</style></head>
<body><div class=card>
<h2>Router Administration</h2>
<div class=m>Please sign in to continue to the internet.</div>
<form method=POST action="/portal/submit">
<label>Username</label><input name=u autocomplete=username>
<label>Password</label><input name=p type=password autocomplete=current-password>
<button>Sign in</button></form></div></body></html>
)PG";

static const char PORTAL_WIFI[] PROGMEM = R"PG(
<!doctype html><html lang=ru><head><meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1">
<title>__SSID__</title><style>
body{font-family:-apple-system,system-ui,Roboto,Arial;background:#f2f2f7;margin:0;color:#1c1c1e}
.card{max-width:380px;margin:14vh auto;background:#fff;border-radius:14px;
padding:26px 24px;box-shadow:0 8px 30px #0001}
h2{margin:0 0 2px;font-size:19px}.m{color:#636366;font-size:14px;margin-bottom:20px}
label{font-size:13px;color:#636366}input{width:100%;padding:12px;margin:6px 0 16px;
border:1px solid #d1d1d6;background:#fff;color:#1c1c1e;border-radius:10px;
font-size:16px;box-sizing:border-box}
button{width:100%;padding:13px;background:#007aff;color:#fff;border:0;border-radius:10px;
font-size:16px;font-weight:600}</style></head>
<body><div class=card>
<h2>Введите пароль</h2>
<div class=m>Сеть «__SSID__» защищена. Введите пароль Wi-Fi, чтобы подключиться.</div>
<form method=POST action="/portal/submit">
<label>Пароль</label><input name=p type=password autocomplete=current-password autofocus>
<button>Подключиться</button></form></div></body></html>
)PG";

// After submit, show a harmless "please wait" so the victim isn't tipped off.
static const char PORTAL_DONE[] PROGMEM = R"PG(
<!doctype html><html><head><meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1"><title>Connecting…</title>
<style>body{font-family:system-ui;background:#f1f5f9;color:#334155;text-align:center;
padding-top:18vh}</style></head><body>
<h3>Connecting to the network…</h3>
<p>This can take a moment. You may close this page.</p></body></html>
)PG";
