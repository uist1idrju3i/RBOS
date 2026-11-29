sleep_ms(1) until $nfc_worker_start
NFC.start(text: "worker", lang: "en")
$nfc_worker_active = true
sleep_ms(1) until $nfc_worker_finish
