before = NativeFixture.backend_calls
begin
  Power.system_off(wake: :button0)
  raise "System OFF accepted from worker"
rescue RuntimeError => error
  raise unless error.message == "System OFF requires the system task"
end
raise "Unauthorized System OFF reached backend" unless NativeFixture.backend_calls == before
puts "PASS: System OFF denied to another task without backend access"
