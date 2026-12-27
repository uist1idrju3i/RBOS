class ADC
  def read_raw
    __measure(false)
  end

  def read_voltage
    __measure(true)
  end

  alias read read_voltage

  def __measure(voltage)
    request = __start(voltage)
    begin
      result = __poll(request)
      while result.nil?
        sleep_ms(1)
        result = __poll(request)
      end
      result
    ensure
      __finish(request)
    end
  end
end
