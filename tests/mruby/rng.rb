NativeFixture.rng_fail(1)
calls = NativeFixture.backend_calls
raise "RNG empty result" unless RNG.bytes(0) == ""
raise "RNG empty request reached backend" unless NativeFixture.backend_calls == calls

begin
  RNG.bytes(16)
  raise "RNG failure returned bytes"
rescue RuntimeError => error
  raise unless error.message == "Driver failure"
end

NativeFixture.rng_fail(0)
bytes = RNG.bytes(256)
raise "RNG binary result" unless bytes.bytesize == 256 && bytes.getbyte(0) == 0 && bytes.getbyte(255) == 255
raise "RNG recovery failed" unless RNG.bytes(2) == "\x00\x01"
puts "PASS: RNG binary bytes and failure recovery"
