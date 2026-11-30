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

def check_spi_arguments
  bus = SPI.new()
  host_argument_case("spi-arg-1", ArgumentError, true) { SPI.new(22, 22) }
  host_argument_case("spi-arg-2", TypeError, true) { SPI.new([]) }
  host_argument_case("spi-arg-3", RangeError, true) { SPI.new(21) }
  host_argument_case("spi-arg-4", RangeError, true) { SPI.new(23) }
  host_argument_case("spi-arg-5", ArgumentError, true) { SPI.new(speed: 1) }
  host_argument_case("spi-arg-6", ArgumentError, true) { bus.setmode(22, 22) }
  host_argument_case("spi-arg-7", TypeError, true) { bus.setmode(mode: []) }
  host_argument_case("spi-arg-8", RangeError, true) { bus.setmode(mode: -1) }
  host_argument_case("spi-arg-9", RangeError, true) { bus.setmode(mode: 4) }
  host_argument_case("spi-arg-10", ArgumentError, true) { bus.setmode(speed: 1) }
  host_argument_case("spi-arg-11", TypeError, true) { bus.write(nil) }
  host_argument_case("spi-arg-12", TypeError, true) { bus.write([true]) }
  host_argument_case("spi-arg-13", RangeError, true) { bus.write(-1) }
  host_argument_case("spi-arg-14", RangeError, true) { bus.write(256) }
  host_argument_case("spi-arg-15", ArgumentError, true) { bus.read() }
  host_argument_case("spi-arg-16", ArgumentError, true) { bus.read(1, 1) }
  host_argument_case("spi-arg-17", TypeError, true) { bus.read(nil) }
  host_argument_case("spi-arg-18", TypeError, true) { bus.read([]) }
  host_argument_case("spi-arg-19", RangeError, true) { bus.read(-1) }
  host_argument_case("spi-arg-20", RangeError, true) { bus.read(257) }
  host_argument_case("spi-arg-21", ArgumentError, true) { bus.transfer() }
  host_argument_case("spi-arg-22", ArgumentError, true) { bus.transfer(0, 1, 1) }
  host_argument_case("spi-arg-23", TypeError, true) { bus.transfer(0, nil) }
  host_argument_case("spi-arg-24", TypeError, true) { bus.transfer(true) }
  host_argument_case("spi-arg-25", RangeError, true) { bus.transfer(0, -1) }
  host_argument_case("spi-arg-26", RangeError, true) { bus.transfer(1, 256) }
  host_argument_case("spi-arg-27", ArgumentError, true) { bus.close(nil) }
  host_argument_case("spi-arg-28", ArgumentError, true) { bus.close(unit: 22) }
  host_argument_case("spi-arg-29", ArgumentError, true) { bus.__start([]) }
  host_argument_case("spi-arg-30", ArgumentError, true) { bus.__start([], 1, 1) }
  host_argument_case("spi-arg-31", TypeError, true) { bus.__start(1, nil) }
  host_argument_case("spi-arg-32", ArgumentError, true) { bus.__start([], 1, unit: 22) }
  host_argument_case("spi-arg-33", ArgumentError, true) { bus.__poll(nil) }
  host_argument_case("spi-arg-34", ArgumentError, true) { bus.__poll(unit: 22) }
  host_argument_case("spi-arg-35", ArgumentError, true) { bus.__cancel(nil) }
  host_argument_case("spi-arg-36", ArgumentError, true) { bus.__cancel(unit: 22) }
  host_argument_case("spi-arg-37", ArgumentError, true) { bus.__transfer([]) }
  host_argument_case("spi-arg-38", ArgumentError, true) { bus.__transfer([], nil, 1) }
  host_argument_case("spi-arg-39", TypeError, true) { bus.__transfer(true, nil) }
  before = NativeFixture.backend_calls
  bus.close
  raise "SPI close did not reach backend once" unless NativeFixture.backend_calls == before + 1
end

check_spi_arguments
puts "PASS: SPI argument matrix"
