def host_argument_case(id, error, no_backend)
  before = NativeFixture.backend_calls
  begin
    yield
  rescue error
    raise id + " reached backend" if no_backend && NativeFixture.backend_calls != before
    return
  end
  raise id
end

def check_i2c_arguments
  i2c = I2C.new()
  host_argument_case("i2c-arg-1", ArgumentError, true) { I2C.new(21, 21) }
  host_argument_case("i2c-arg-2", TypeError, true) { I2C.new([]) }
  host_argument_case("i2c-arg-3", RangeError, true) { I2C.new(20) }
  host_argument_case("i2c-arg-4", RangeError, true) { I2C.new(22) }
  host_argument_case("i2c-arg-5", ArgumentError, true) { I2C.new(frequency: 100000, freq: 100000) }
  host_argument_case("i2c-arg-6", RuntimeError, true) { I2C.new() }
  host_argument_case("i2c-arg-7", ArgumentError, true) { i2c.write() }
  host_argument_case("i2c-arg-8", TypeError, true) { i2c.write(0x50, nil) }
  host_argument_case("i2c-arg-9", TypeError, true) { i2c.write(0x50, [true]) }
  host_argument_case("i2c-arg-10", RangeError, true) { i2c.write(-1) }
  host_argument_case("i2c-arg-11", RangeError, true) { i2c.write(128) }
  host_argument_case("i2c-arg-13", ArgumentError, true) { i2c.read(0x50) }
  host_argument_case("i2c-arg-14", TypeError, true) { i2c.read(0x50, nil) }
  host_argument_case("i2c-arg-15", TypeError, true) { i2c.read(0x50, []) }
  host_argument_case("i2c-arg-16", RangeError, true) { i2c.read(0x50, -1) }
  host_argument_case("i2c-arg-17", RangeError, true) { i2c.read(0x50, 257) }
  host_argument_case("i2c-arg-19", ArgumentError, true) { i2c.write_then_read(0x50) }
  host_argument_case("i2c-arg-20", TypeError, true) { i2c.write_then_read(0x50, 1, [true]) }
  host_argument_case("i2c-arg-22", ArgumentError, true) { i2c.close(0) }
  host_argument_case("i2c-arg-24", TypeError, true) { i2c.__start(0x50, nil, 1) }
  host_argument_case("i2c-arg-26", ArgumentError, true) { i2c.__poll(0) }
  host_argument_case("i2c-arg-28", ArgumentError, true) { i2c.__cancel(0) }
  host_argument_case("i2c-arg-30", ArgumentError, true) { i2c.__transfer() }
  before_close = NativeFixture.backend_calls
  i2c.close
  raise "I2C close did not reach backend once" unless NativeFixture.backend_calls == before_close + 1
  host_argument_case("i2c-arg-12", RuntimeError, true) { i2c.write(0x50, 1) }
  host_argument_case("i2c-arg-18", RuntimeError, true) { i2c.read(0x50, 1) }
  host_argument_case("i2c-arg-21", RuntimeError, true) { i2c.write_then_read(0x50, 1, 7) }
  host_argument_case("i2c-arg-23", ArgumentError, true) { i2c.close(0) }
  host_argument_case("i2c-arg-25", RuntimeError, true) { i2c.__start(0x50, nil, [1]) }
  host_argument_case("i2c-arg-27", RuntimeError, true) { i2c.__poll() }
  host_argument_case("i2c-arg-29", ArgumentError, true) { i2c.__cancel(0) }
  host_argument_case("i2c-arg-31", RuntimeError, true) { i2c.__transfer(0x50, 1, []) }
end
check_i2c_arguments
puts 'PASS: I2C argument matrix'
