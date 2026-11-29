NativeFixture.clock_set_us(0, 0)
raise "Clock starts at zero in the fixture" unless Clock.monotonic_us == 0.0 && Clock.monotonic_ms == 0.0

NativeFixture.clock_set_us(0, 999)
raise "Clock rounds milliseconds down" unless Clock.monotonic_us == 999.0 && Clock.monotonic_ms == 0.0
NativeFixture.clock_set_us(0, 1000)
raise "Clock crosses a millisecond boundary" unless Clock.monotonic_ms == 1.0

NativeFixture.clock_set_us(2_000_000_000, 0)
earlier = Clock.monotonic_us
raise "Clock truncated the counter" unless earlier == 2_000_000_000_000_000.0
raise "Clock lost the millisecond unit" unless Clock.monotonic_ms == 2_000_000_000_000.0
NativeFixture.clock_set_us(2_000_000_000, 1)
raise "Clock lost one microsecond" unless Clock.monotonic_us - earlier == 1.0
raise "Clock reading changed a frozen counter" unless Clock.monotonic_us - earlier == 1.0
puts "PASS: Clock millisecond floor and wide microsecond precision"
