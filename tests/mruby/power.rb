NativeFixture.power_busy(1)
begin
  Power.system_off(wake: :button1)
  raise "System OFF accepted while busy"
rescue RuntimeError => error
  raise unless error.message == "Device busy"
end
raise "Busy request was recorded" unless NativeFixture.power_requests == 0

NativeFixture.power_busy(0)
raise "System OFF fake did not return nil" unless Power.system_off(wake: :button1).nil?
sleep_ms 10
raise "System OFF fake recorded an unexpected request count" unless NativeFixture.power_requests == 1
puts "PASS: System OFF busy rejection and fake return"
