This repository contains two C++ programs I used to test RINEX-assisted acquisition with GNSS-SDR and an RTL-SDR Blog V3.

Project purpose

This work is part of a larger project studying Vegetation Optical Depth (VOD) with GNSS signals. VOD uses the change in received GPS signal strength to estimate vegetation water content. The main project compares a proprietary SparkFun GNSS receiver with GNSS-SDR using a low-cost RTL-SDR Blog V3. The RTL-SDR allows the signal-processing steps to be viewed and changed through GNSS-SDR. However, it had trouble acquiring and maintaining weak GPS signals. This was especially important for measurements under vegetation or indoors, where the signals were already attenuated.

The purpose of these programs was to use recent information from the SparkFun receiver to help GNSS-SDR process the RTL-SDR data. Instead of searching every GPS satellite across the full Doppler range, GNSS-SDR can start with a smaller list of likely satellites and smaller Doppler search ranges.

Intended Real-Time Use

In practice, this method would need to work with live data rather than saved recordings. The SparkFun receiver would provide current satellite and Doppler information while GNSS-SDR receives the GPS signal through the RTL-SDR. The assistance would need to be passed to GNSS-SDR quickly enough for the satellite information to still be useful.

That real-time connection has not been implemented yet. The current parser expects a completed RINEX observation file, and the configuration generator creates a static configuration before GNSS-SDR starts. A future version would need a way to read current SparkFun data, update the selected satellites and Doppler ranges, and provide those updates to the live GNSS-SDR process.

How it works

1. The SparkFun receiver records a RINEX observation file.
2. The RTL-SDR records GPS L1 signal samples from approximately the same time.
3.GPS_PARSER.cpp reads the newest usable RINEX observation epoch.
4. The parser ranks the GPS satellites by SNR and selects up to eight.
5. The parser saves the PRN, carrier phase, and Doppler for each selected satellite in top_sats.txt.
6. CONFIG_GENERATOR.cpp reads top_sats.txt and Template_Config.conf.
7. The generator assigns the selected PRNs to GNSS-SDR channels and creates smaller Doppler search ranges.
8. GNSS-SDR processes the RTL-SDR recording with the generated configuration.

The format of top_sats.txt is:
PRN carrier_phase doppler

Navigation-data limitation

The parser only uses the RINEX observation file. It provides:

1. likely satellite PRNs
2. recent Doppler estimates
3. carrier-phase values

It does not currently give GNSS-SDR the satellites' broadcast navigation data or ephemerides. GNSS-SDR still has to maintain tracking long enough to decode that information from the weak signal. If the receiver repeatedly loses lock, it may never collect enough navigation data to calculate a position.

A future version may also provide a matching RINEX navigation file from the SparkFun receiver. Supplying recent ephemerides could reduce how much navigation information GNSS-SDR must decode from the weak RTL-SDR signals. GNSS-SDR would still need to acquire and track at least four usable satellite signals.

Other limitations

1. The parser currently selects GPS L1 observations only.
2. The current programs work with completed files and do not operate in real time.
3. GNSS-SDR currently has to be started with a static generated configuration.
4. Doppler estimates become less useful as time passes.
5. The SparkFun and SDR recordings need to be collected close together in time.
6. Clock error in the RTL-SDR can shift the Doppler seen by GNSS-SDR.
7. A smaller search range can miss a satellite if the Doppler estimate is wrong.
8. Satellite assistance cannot correct antenna, oscillator, gain, or tracking-loop problems.
9. Better acquisition does not guarantee stable tracking or a position fix.

Future work

1. Supply matching RINEX navigation ephemerides to GNSS-SDR.
2. Include approximate receiver time and position.
3. Read current satellite information directly from the SparkFun receiver.
4. Pass updated PRNs and Doppler ranges to GNSS-SDR while it is running.
5. Replace the offline recording workflow with live RTL-SDR input.
6. Test different Doppler window sizes.
7. Record acquisition time for each satellite instead of only counting events.
8. Test with additional outdoor and under-canopy recordings.
9. Determine whether the main failure is acquisition, bit synchronization, navigation decoding, or tracking stability.
