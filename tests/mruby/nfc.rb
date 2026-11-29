def nfc_error(type, message = nil)
  yield
  raise "NFC accepted an invalid request"
rescue ArgumentError, TypeError, RangeError, RuntimeError => error
  raise unless error.class == type && (!message || error.message == message)
end

nfc_error(ArgumentError) { NFC.start }
nfc_error(ArgumentError) { NFC.start(uri: "https://a", text: "a", lang: "en") }
nfc_error(ArgumentError) { NFC.start(text: "a") }
nfc_error(ArgumentError) { NFC.start(uri: "https://a", extra: nil) }
nfc_error(ArgumentError) { NFC.start("https://a") }
nfc_error(ArgumentError) { NFC.stop(extra: nil) }
nfc_error(ArgumentError) { NFC.start(uri: "relative/path") }
nfc_error(ArgumentError) { NFC.start(uri: "https://a b") }
nfc_error(ArgumentError) { NFC.start(text: "\xff", lang: "en") }
nfc_error(ArgumentError) { NFC.start(text: "", lang: "en") }
nfc_error(ArgumentError) { NFC.start(text: "a", lang: "en--US") }
nfc_error(TypeError) { NFC.start(uri: nil) }
nfc_error(TypeError) { NFC.start(text: "a", lang: :en) }
nfc_error(RangeError) { NFC.start(text: "a", lang: "x" * 64) }
nfc_error(RangeError) { NFC.start(uri: "x:" + "a" * 979) }

uri = "https://a"
raise "NFC start return" unless NFC.start(uri: uri).nil?
uri << "/changed"
uri_record = "\xd1\x01\x0aU\x00https://a"
raise "NFC URI bytes" unless NativeFixture.nfc_payload == uri_record
nfc_error(RuntimeError, "Device busy") { NFC.start(text: "new", lang: "en") }
raise "NFC changed active payload" unless NativeFixture.nfc_payload == uri_record
NativeFixture.nfc_fail(1)
nfc_error(RuntimeError, "Driver failure") { NFC.stop }
raise "NFC failed stop released payload" unless NativeFixture.nfc_payload == uri_record
NativeFixture.nfc_fail(0)
raise "NFC stop return" unless NFC.stop.nil? && NFC.stop.nil? && NativeFixture.nfc_payload.nil?

NativeFixture.nfc_fail(1)
nfc_error(RuntimeError, "Driver failure") { NFC.start(text: "hi", lang: "en") }
raise "NFC failed start acquired ownership" unless NativeFixture.nfc_payload.nil?
NativeFixture.nfc_fail(0)
NFC.start(text: "é", lang: "en")
raise "NFC Text bytes" unless NativeFixture.nfc_payload == "\xd1\x01\x05T\x02en\xc3\xa9"
NFC.stop

NFC.start(uri: "x:" + "a" * 978)
long_record = "\xc1\x01\x00\x00\x03\xd5U\x00x:" + "a" * 978
raise "NFC long URI bytes" unless NativeFixture.nfc_payload == long_record
NFC.stop
puts "PASS: NFC NDEF bytes, limits and backend failures"

def nfc_wait(message)
  deadline = NativeFixture.adc_time + 1000
  until yield
    raise message if NativeFixture.adc_time >= deadline
    sleep_ms(1)
  end
end

$nfc_worker_start = true
nfc_wait("NFC worker did not start") { $nfc_worker_active }
calls = NativeFixture.backend_calls
nfc_error(RuntimeError, "Device busy") { NFC.stop }
nfc_error(RuntimeError, "Device busy") { NFC.start(uri: "https://a") }
raise "NFC non-owner accessed backend" unless NativeFixture.backend_calls == calls
$nfc_worker_finish = true
nfc_wait("NFC task termination leaked payload") { NativeFixture.nfc_payload.nil? }
NFC.start(uri: "https://a")
NFC.stop
puts "PASS: NFC ownership and task termination"
