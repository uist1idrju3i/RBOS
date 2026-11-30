bus = I2C.new
raise "I2C default" unless NativeFixture.i2c_speed == 100_000
raise "I2C write count" unless bus.write(0x50, 0, [1, 2], "\xff") == 4
raise "I2C write bytes" unless NativeFixture.i2c_tx == "\x00\x01\x02\xff"
raise "I2C read bytes" unless bus.read(0x50, 3) == "PQR" && NativeFixture.i2c_tx == ""
raise "I2C repeated start" unless bus.write_then_read(0x50, 2, 7) == "PQ" &&
                                  NativeFixture.i2c_tx == "\x07"
NativeFixture.i2c_control(4)
raise "I2C short write" unless bus.write(0x50, "ab") == 1
raise "I2C short read" unless bus.read(0x50, 2) == "P"
NativeFixture.i2c_control(2)
begin
  bus.read(0x50, 1)
  raise "I2C driver error missing"
rescue RuntimeError => error
  raise unless error.message == "Driver failure"
end
NativeFixture.i2c_control(0)
bus.close
bus = I2C.new(21, freq: 400_000)
raise "I2C alternate frequency" unless NativeFixture.i2c_speed == 400_000
bus.close
puts "PASS: I2C bytes, repeated start and short transfers"

$i2c_worker_start = true
deadline = Clock.monotonic_ms + 250
until $i2c_worker_owner
  raise "I2C worker did not get bus" if Clock.monotonic_ms >= deadline
  sleep_ms(1)
end
raise "I2C bus was not open and idle" unless NativeFixture.i2c_open && !NativeFixture.i2c_transfer_active
before = NativeFixture.backend_calls
[:write, :read, :write_then_read].each do |operation|
  begin
    case operation
    when :write then $i2c_worker_owner.write(0x50, "x")
    when :read then $i2c_worker_owner.read(0x50, 1)
    when :write_then_read then $i2c_worker_owner.write_then_read(0x50, 1, "x")
    end
    raise "I2C #{operation} allowed from non-owner"
  rescue RuntimeError => error
    raise unless error.message == "Device busy"
  end
end
raise "I2C non-owner reached backend" unless NativeFixture.backend_calls == before

NativeFixture.i2c_control(1)
$i2c_worker_transfer = true
deadline = Clock.monotonic_ms + 250
until NativeFixture.i2c_transfer_active
  raise "I2C worker did not start a transfer" if Clock.monotonic_ms >= deadline
  sleep_ms(1)
end
begin
  I2C.new
  raise "I2C acquired despite active owner"
rescue RuntimeError => error
  raise unless error.message == "Device busy"
end
worker = Task.get("i2c-owner")
raise "I2C bus closed before cancellation" unless NativeFixture.i2c_open
worker.terminate
deadline = Clock.monotonic_ms + 250
while NativeFixture.i2c_open
  raise "I2C cancellation did not close the bus" if Clock.monotonic_ms >= deadline
  sleep_ms(1)
end
raise "I2C transfer stayed active after cancellation" if NativeFixture.i2c_transfer_active
NativeFixture.i2c_control(0)
bus = I2C.new
raise "I2C after cancellation" unless bus.read(0x50, 1) == "P"
bus.close
NativeFixture.i2c_control(1)
bus = I2C.new
begin
  bus.read(0x50, 1)
  raise "I2C timeout missing"
rescue RuntimeError => error
  raise unless error.message == "Device timeout"
end
NativeFixture.i2c_control(0)
I2C.new.close
puts "PASS: I2C ownership and cancellation"
