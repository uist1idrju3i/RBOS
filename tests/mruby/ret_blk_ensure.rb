def read_with_block(samples, cleanup)
  begin
    loop do
      result = samples.shift
      return result unless result.nil?
      raise "samples exhausted" if samples.empty?
      sleep_ms(1)
    end
  ensure
    cleanup << :finished
  end
end

samples = [nil, 42]
cleanup = []
raise "wrong block return value" unless read_with_block(samples, cleanup) == 42
raise "block returned before the second poll" unless samples.empty?
raise "block ensure did not run exactly once" unless cleanup == [:finished]
puts "PASS: bytecode compatibility ret_blk_ensure"
