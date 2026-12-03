from opentrons import protocol_api
from contextlib import nullcontext
import os
import sys
from enum import Enum

class dotdict(dict):
    """dot.notation access to dictionary attributes"""
    __getattr__ = dict.get
    __setattr__ = dict.__setitem__
    __delattr__ = dict.__delitem__

metadata = {'apiLevel': '2.24', 
            'protocolName': 'eviDense OT-2 Device Demo',
            'author': 'DaZw'}
            
safety_height = 40
MTP_START_WELLS = tuple(
    "{}{}".format(row, column)
    for column in range(1, 13)
    for row in "ABCDEFGH"
)
MTP_START_WELL_TO_OFFSET = {
    well: offset for offset, well in enumerate(MTP_START_WELLS)
}
MTP_START_WELL_CHOICES = [
    {"display_name": well, "value": well} for well in MTP_START_WELLS
]
MTP_START_WELL_DEFAULT = "A1"
    
class Speed(Enum):
    CUVETTE_PICKUP_DOWN  = 10.0
    CUVETTE_PICKUP_UP    = 10.0
    CUVETTE_MEASURE_DOWN = 30.0
    CUVETTE_MEASURE_UP   = 30.0

class Instrument:
    
    def __init__(self, protocol):
        self.protocol   = protocol
        self.mtp_start_well = str(protocol.params.mtp_start_well)
        self.mtp_offset = MTP_START_WELL_TO_OFFSET[self.mtp_start_well]
        self.nr_of_replicates = self.protocol.params.nr_of_replicates
        self.total_source_positions = 1 + self.protocol.params.number_of_samples

        self.workdeck   = { 'sample_plate'    : protocol.load_labware('corning_96_wellplate_360ul_flat',      '5'),
                            'evidense'        : protocol.load_labware('hse_evidense_pilot_right_20ul_tip_v3', '4'),
                            'tiprack_20'      : protocol.load_labware('opentrons_96_filtertiprack_20ul',      '6'),
                          }
        
        self.workdeck   = dotdict(self.workdeck)
        well_slice = slice(self.mtp_offset, self.mtp_offset + self.total_source_positions)
        self.sample_wells = self.workdeck.sample_plate.wells()[well_slice]
        
        self.cuvette_well_index     = 1        
        
        if not protocol.is_simulating():
            path = '/var/lib/jupyter/notebooks/runs/evidense'
            os.makedirs(path, exist_ok=True)            
            self.run = evidense.Run(self.nr_of_replicates, path = path)

        self.pipette20_x1   = protocol.load_instrument('p20_single_gen2', 'left', tip_racks=[self.workdeck.tiprack_20])
        self.cuvette_source = self.workdeck.evidense
        
    def tip_pickup(self):
        self.pipette20_x1.pick_up_tip()

    def tip_drop(self):
        self.pipette20_x1.drop_tip()
    
    def sample_aspirate(self, volume, position, height=1):
        well = self.sample_wells[position]
        self.pipette20_x1.aspirate(volume, well.bottom(height))

    def cuvette_pickup(self):
        well = self.cuvette_source.wells()[self.cuvette_well_index]
        self.cuvette_well_index = self.cuvette_well_index + 1
        self.pipette20_x1.move_to(well.top())
        self.pipette20_x1.move_to(location = well.bottom(), speed = Speed.CUVETTE_PICKUP_DOWN.value, publish = False)
        self.protocol.delay(seconds = 0.5)
        self.pipette20_x1.move_to(location = well.top(),                   speed = Speed.CUVETTE_PICKUP_UP.value, publish = False)
        self.pipette20_x1.move_to(location = well.top(z = safety_height), publish = False)

    def check_if_cuvette_holder_is_empty(self):
        if not self.protocol.is_simulating():
            if not self.run.check_empty():
                self.protocol.pause("Cuvette holder is not empty! Fix it and go ahead.")

    def move_over_cg(self):
        cuvette_guide  = self.workdeck.evidense.well('A14')
        self.pipette20_x1.move_to(location = cuvette_guide.top(z = safety_height), publish = False)
        
    def move_into_cg(self): 
        cuvette_guide  = self.workdeck.evidense.well('A14')
        self.pipette20_x1.move_to(location = cuvette_guide.top(z = safety_height), publish = False)
        self.pipette20_x1.move_to(location = cuvette_guide.top(), publish = False)

        self.pipette20_x1.move_to(location = cuvette_guide.top(), publish = False)
        self.pipette20_x1.move_to(location = cuvette_guide.bottom(), speed = Speed.CUVETTE_MEASURE_DOWN.value, publish = False)
        
    def move_out_of_cg(self):
        cuvette_guide  = self.workdeck.evidense.well('A14')
        self.pipette20_x1.move_to(location = cuvette_guide.top(), speed = Speed.CUVETTE_MEASURE_UP.value, publish = False)
        self.pipette20_x1.move_to(location = cuvette_guide.top(z = safety_height), publish = False)
                
    def comment(self, position, replicate):
        well_name = self.sample_wells[position].well_name
        
        if position == 0:
            sample_type = "Blank"
        else:
            sample_type = "Sample"
    
        return "{}@{}-replicate-{}".format(sample_type, well_name, replicate + 1)
   
    def measure_with_1_channel(self, position, replicate):
        VOLUME = 10.5 #ul
        EXTRA  = 0.5  #ul

        self.check_if_cuvette_holder_is_empty()
        
        if not self.protocol.is_simulating():
            ret = self.run.auto_measure_start()
            if ret.result != evidense.AutoMeasurementResult.IN_PROGRESS:
                self.protocol.pause("Auto measure ret.result ({}) is not IN_PROGRESS!".format(ret.result))

        self.move_over_cg()
        self.move_into_cg()
        self.pipette20_x1.dispense(VOLUME)
        self.protocol.delay(3.0)
        self.move_out_of_cg()
        self.pipette20_x1.aspirate(VOLUME + EXTRA)

        if not self.protocol.is_simulating():
            status = self.run.auto_measurement_wait_for_completion(timeout_ms=1000)
            if (status.progress != evidense.AutoMeasurementProgress.OFF or status.result != evidense.AutoMeasurementResult.SUCCESS):
                self.protocol.comment("AutoMeasure did not complete successfully: progress={}, result={}. " "Review the device status before continuing.".format(status.progress,status.result))
            else:
                self.run.auto_measurement_result(self.comment(position, replicate))

        return True

    def aspirate_from_sample_plate_and_measure(self):
        VOLUME = 12

        try:
            if not self.protocol.is_simulating():
                self.run.auto_measure_baseline()
      
            for position in range(self.total_source_positions):
                for replicate in range(self.nr_of_replicates):
                    self.tip_pickup()
                    self.sample_aspirate(VOLUME, position)
                    self.cuvette_pickup()
                    self.measure_with_1_channel(position, replicate)
                    self.tip_drop()
        except Exception as error:
            self.protocol.pause(str(error))

def run(protocol: protocol_api.ProtocolContext):

    if not protocol.is_simulating():
        global evidense
        from hse import evidense
        
    total_source_positions = 1 + protocol.params.number_of_samples
    total_measurements = total_source_positions * protocol.params.nr_of_replicates
    mtp_start_well = str(protocol.params.mtp_start_well)
    assert total_measurements <= 96, "The total number of measurements must be less or equal 96."
    assert mtp_start_well in MTP_START_WELL_TO_OFFSET, "The MTP start well must be between A1 and H12."
    assert MTP_START_WELL_TO_OFFSET[mtp_start_well] + total_source_positions <= 96, "The selected MTP well range must fit on the sample plate."
        
    i = Instrument(protocol)
    run_context = i.run if not protocol.is_simulating() else nullcontext()
    with run_context:
        if not protocol.is_simulating():
            i.run.device.logging() # delete all log messages until now
            i.run.storage.add_dict("parameters", { 'number_of_samples'  : protocol.params.number_of_samples,
                                                   'nr_of_replicates'   : protocol.params.nr_of_replicates,
                                                   'mtp_start_well'     : i.mtp_start_well,
                                                   'protocol'           : metadata['protocolName']
                                                 })

        i.aspirate_from_sample_plate_and_measure()

        if not protocol.is_simulating():
            i.run.export_as_csv()

def add_parameters(parameters):

    parameters.add_int(
        variable_name="nr_of_replicates",
        display_name="Number of replicates",
        description="Number of measurements from each blank and sample source well",
        default = 1,
        minimum = 1,
        maximum = 8
    )

    parameters.add_int(
        variable_name="number_of_samples",
        display_name="Number of samples",
        description="The total number of measurements must be less or equal 96.",
        default = 1,
        minimum = 1,
        maximum = 95
    )

    parameters.add_str(
        variable_name="mtp_start_well",
        display_name="MTP start well",
        description="First sample-plate well. Positions follow the order A1, B1, ..., H12.",
        default=MTP_START_WELL_DEFAULT,
        choices=MTP_START_WELL_CHOICES,
    )
