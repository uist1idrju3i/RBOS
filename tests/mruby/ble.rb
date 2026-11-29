def ble_error(type, message = nil)
  yield
  raise "BLE accepted an invalid request"
rescue ArgumentError, TypeError, RangeError, RuntimeError => error
  raise unless error.class == type && (!message || error.message == message)
end

ble_error(RangeError) { BLE.advertise(name: "RBOS", manufacturer_data: "x") }
ble_error(ArgumentError) { BLE.advertise(name: "a\x00") }
ble_error(RangeError) { BLE.advertise(name: "x" * 23, manufacturer_data: "\x34\x12") }
ble_error(RuntimeError, "Device busy") { BLE.value = "unowned" }

name = "RBOS"
manufacturer = "\x34\x12\xff"
raise "BLE advertise result" unless BLE.advertise(name: name, manufacturer_data: manufacturer).nil?
name << "more"
manufacturer << "more"
raise "BLE lost advertising bytes" unless NativeFixture.ble_data(0) == "RBOS" &&
  NativeFixture.ble_data(1) == "\x34\x12\xff"
BLE.advertise(name: "x" * 26, manufacturer_data: nil)
raise "BLE did not clear manufacturer data" unless NativeFixture.ble_data(1) == ""
BLE.advertise(name: "x" * 22, manufacturer_data: "\x34\x12")

value = "\x00\xff" * 10
raise "BLE assignment result" unless (BLE.value = value) == value
value << "more"
raise "BLE failed to copy value" unless NativeFixture.ble_data(2) == "\x00\xff" * 10
raise "BLE disconnected state" if BLE.connected? || BLE.subscribed? || BLE.notify
NativeFixture.ble_control(1)
raise "BLE sent without CCCD" unless BLE.connected? && !BLE.subscribed? && !BLE.notify
NativeFixture.ble_control(3)
raise "BLE did not queue notification" unless BLE.subscribed? && BLE.notify
BLE.value = ""
raise "BLE queue overflow changed queued value" if BLE.notify || NativeFixture.ble_data(3) != "\x00\xff" * 10
NativeFixture.ble_control(11)
raise "BLE did not queue empty value" unless BLE.notify && NativeFixture.ble_data(3) == ""
NativeFixture.ble_control(27)
raise "BLE did not defer to MCUmgr" unless BLE.subscribed? && !BLE.notify

NativeFixture.ble_control(4)
ble_error(RuntimeError, "Driver failure") { BLE.value = "failed" }
ble_error(RuntimeError, "Driver failure") { BLE.close }
raise "BLE failed close changed advertising" unless NativeFixture.ble_data(0) == "x" * 22
NativeFixture.ble_control(0)
raise "BLE close result" unless BLE.close.nil? && BLE.close.nil?
puts "PASS: BLE advertising, value and notification contract"

def ble_wait(message)
  deadline = NativeFixture.adc_time + 1000
  until yield
    raise message if NativeFixture.adc_time >= deadline
    sleep_ms(1)
  end
end

$ble_worker_start = true
ble_wait("BLE worker did not start") { $ble_worker_active }
calls = NativeFixture.backend_calls
ble_error(RuntimeError, "Device busy") { BLE.close }
ble_error(RuntimeError, "Device busy") { BLE.notify }
ble_error(RuntimeError, "Device busy") { BLE.advertise(name: "non-owner") }
raise "BLE non-owner reached backend" unless NativeFixture.backend_calls == calls
$ble_worker_finish = true
ble_wait("BLE task termination leaked state") { NativeFixture.ble_data(0) == "" }
raise "BLE task termination leaked value" unless NativeFixture.ble_data(2) == ""
BLE.advertise(name: "next")
BLE.close
puts "PASS: BLE ownership and task termination"
