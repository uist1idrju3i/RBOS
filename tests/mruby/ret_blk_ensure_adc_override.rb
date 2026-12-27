class ADC
  def __measure(voltage)
    request = __start(voltage)
    begin
      loop do
        result = __poll(request)
        return result unless result.nil?
        sleep_ms(1)
      end
    ensure
      __finish(request)
    end
  end
end
