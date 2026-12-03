
using Hse.EviDense;

internal class Program
{
    Device device { get; set; }
    BlankCorrection? blankCorrection { get; set; }

    StorageMeasurement storage{ get; set; }

    public Program()
    {
        device = new Device();
        storage = new StorageMeasurement();
        var sn = device.SerialNumber();
        Console.WriteLine($"Found eviDense module SN{sn}");
    }

    void PickupTip()
    {
        //The liquid handler picks up a tip.

    }
    void AspirateFromSample()
    {
        //Aspirate at least 11ul sample.
    }

    void PickUpCuvette()
    {
        //Pick up with the tip a cuvette.
    }

    void MoveOverCuvetteGuide()
    {
        //Move the tip with the cuvette over the eviDense cuvette guide.
    }
       
    void DispenseToSample()
    {
        //Dispense the sample back.
    }

    void DisposeTipWithAttachedCuvette()
    {
        //Dispose the tip with attached cuvette.
    }

    void MoveCuvetteInCuvetteGuide()
    {
        //Move the tip/sample/cuvette combination over the cuvette guide.
    }

    void Dispense(double volume)
    {
        //Dispense the given volume into the cuvette
    }

    void Aspirate(double volume)
    {
        //Transfer the given sample volume from the cuvette back into the tip.
    }

    void MoveCuvetteOutOfCuvetteGuide()
    {
        //Move the cuvette out of the cuvette guide.
    }

    AutoMeasurementStatus WaitForAutoMeasurementProgress(AutoMeasurementProgress expectedProgress, int timeoutMs = 60000)
    {
        DateTime deadline = DateTime.UtcNow.AddMilliseconds(timeoutMs);
        AutoMeasurementStatus status = device.AutoMeasureStatus();
        while (status.Progress != expectedProgress
            && status.Progress != AutoMeasurementProgress.OFF
            && DateTime.UtcNow < deadline)
        {
            Thread.Sleep(50);
            status = device.AutoMeasureStatus();
        }

        if (status.Progress != expectedProgress)
        {
            throw new TimeoutException($"AutoMeasure did not reach {expectedProgress}: {status.Result}");
        }

        return status;
    }

    AutoMeasurementStatus WaitForAutoMeasurementCompletion(int timeoutMs = 60000)
    {
        DateTime deadline = DateTime.UtcNow.AddMilliseconds(timeoutMs);
        AutoMeasurementStatus status = device.AutoMeasureStatus();
        while (status.Progress != AutoMeasurementProgress.OFF && DateTime.UtcNow < deadline)
        {
            Thread.Sleep(50);
            status = device.AutoMeasureStatus();
        }

        if (status.Progress != AutoMeasurementProgress.OFF)
        {
            throw new TimeoutException("AutoMeasure did not complete before the timeout");
        }

        return status;
    }

    Measurement MeasureAutomatically()
    {
        if (!device.IsCuvetteHolderEmpty())
        {
            throw new Exception("Cuvette guide must be empty!");
        }

        // The firmware requires a fresh baseline before each AutoMeasure cycle.
        device.Baseline();
        AutoMeasurementStatus start = device.AutoMeasureStart();
        if (start.Result != AutoMeasurementResult.IN_PROGRESS)
        {
            throw new Exception($"AutoMeasure did not start: {start.Result}");
        }

        var volume = 10.0; // Cuvette volume in ul
        MoveCuvetteInCuvetteGuide();
        Dispense(volume);

        // Keep the cuvette in the guide until the firmware has completed the
        // air and sample measurements, then remove the cuvette.
        WaitForAutoMeasurementProgress(AutoMeasurementProgress.DONE_MEASURING);
        Aspirate(volume);
        MoveCuvetteOutOfCuvetteGuide();

        AutoMeasurementStatus status = WaitForAutoMeasurementCompletion();
        if (status.Result != AutoMeasurementResult.SUCCESS)
        {
            throw new Exception($"AutoMeasure failed: {status.Result}");
        }

        if (!device.IsCuvetteHolderEmpty())
        {
            throw new Exception("Cuvette is stuck in cuvette guide!");
        }

        List<SingleMeasurement> measurements = device.LastMeasurements();
        if (measurements.Count != 3)
        {
            throw new Exception($"Expected three retained measurements, got {measurements.Count}");
        }

        // The device returns retained measurements newest first: sample, air, baseline.
        return new Measurement(measurements[2], measurements[1], measurements[0]);
    }

    void MeasureSampleWithBufferOnly(string comment)
    {
        Measurement firstMeasurement = MeasureAutomatically();
        blankCorrection = firstMeasurement.BlankCorrection();

        storage.Append(firstMeasurement, comment);

        Console.WriteLine($"Calculated blank correction is: {blankCorrection}");
    }

    void MeasureSample(string comment)
    {
        Measurement measurement = MeasureAutomatically();

        if (blankCorrection == null)
        {
            throw new Exception("Blank correction can't be null!");
        }

        var results = measurement.Results(blankCorrection);

        storage.AppendWithResults(measurement, results, comment);

        Console.WriteLine($"{comment} : {results}");
    }

    static int Main(string[] args)
    {
        try
        {
            Program program = new Program();

            bool first = true;
            int sampleCount = 2;

            for (int sample = 0; sample < sampleCount; sample++)
            {
                program.PickupTip();
                program.AspirateFromSample();
                program.PickUpCuvette();
                program.MoveOverCuvetteGuide();
                if (first)
                {
                    program.MeasureSampleWithBufferOnly("Buffer only");
                    first = false;
                }
                else
                {
                    program.MeasureSample($"Sample #{sample}");
                }
                program.DisposeTipWithAttachedCuvette();
            }

            program.storage.Save("data-evidense.json");
        }
        catch (Exception ex)
        { 
            Console.WriteLine(ex.ToString()); 
            return 1; 
        }
        return 0;
   }
}
