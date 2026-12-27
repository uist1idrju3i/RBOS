def read_with_while(samples, trace, fault = nil)
  begin
    begin
      raise fault unless fault.nil?
      result = samples.shift
      while result.nil? && !samples.empty?
        sleep_ms(1)
        result = samples.shift
      end
      result
    rescue ArgumentError => error
      trace << error.message
      :recovered
    ensure
      trace << :inner
    end
  rescue RuntimeError => error
    trace << error.message
    :propagated
  ensure
    trace << :outer
  end
end

samples = [nil, 42]
trace = []
raise "wrong while result" unless read_with_while(samples, trace) == 42
raise "while returned before the second poll" unless samples.empty?
raise "wrong normal cleanup" unless trace == [:inner, :outer]

trace = []
raise "wrong empty result" unless read_with_while([], trace).nil?
raise "wrong empty cleanup" unless trace == [:inner, :outer]

trace = []
fault = ArgumentError.new("inner rescue")
raise "wrong inner rescue result" unless read_with_while([], trace, fault) == :recovered
raise "wrong inner rescue order" unless trace == ["inner rescue", :inner, :outer]

trace = []
fault = RuntimeError.new("outer rescue")
raise "wrong outer rescue result" unless read_with_while([], trace, fault) == :propagated
raise "wrong outer rescue order" unless trace == [:inner, "outer rescue", :outer]
puts "PASS: bytecode compatibility nested_rescue_ensure"
