#include <cmath>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

struct SatInfo
{
    std::string prn;
    double carrierPhase;
    double doppler;
};

int main()
{
    std::ifstream satelliteFile("top_sats.txt");

    std::ifstream baseConfig(
        "\\\\wsl.localhost\\Ubuntu\\home\\chase\\gnss-sdr\\conf\\Template_Config.conf"
    );

    std::ofstream newConfig(
        "\\\\wsl.localhost\\Ubuntu\\home\\chase\\gnss-sdr\\conf\\auto_top_sats.conf"
    );

    if (!satelliteFile.is_open())
    {
        std::cout << "Failed to open top_sats.txt\n";
        return 1;
    }

    if (!baseConfig.is_open())
    {
        std::cout << "Failed to open Template_Config.conf\n";
        return 1;
    }

    if (!newConfig.is_open())
    {
        std::cout << "Failed to create auto_top_sats.conf\n";
        return 1;
    }

    std::vector<SatInfo> sats;
    SatInfo sat;

    while (satelliteFile >> sat.prn >> sat.carrierPhase >> sat.doppler)
    {
        if (!sat.prn.empty() && sat.prn[0] == 'G')
        {
            sats.push_back(sat);
        }
        else if (!sat.prn.empty())
        {
            std::cout << "Skipping non-GPS satellite "
                      << sat.prn << "\n";
        }
    }

    const int gpsCount = static_cast<int>(sats.size());
    std::string line;

    while (std::getline(baseConfig, line))
    {
        if (line.find("Channels_1C.count=") == 0)
        {
            newConfig << "Channels_1C.count=" << gpsCount << "\n";
            continue;
        }

        if (line.find("Channels_1C.in_acquisition=") == 0)
        {
            newConfig << "Channels_1C.in_acquisition="
                      << gpsCount << "\n";
            continue;
        }

        if (line.find("Channels.in_acquisition=") == 0)
        {
            newConfig << "Channels.in_acquisition="
                      << gpsCount << "\n";
            continue;
        }

        if (line.find("Channels_1B.count=") == 0)
        {
            newConfig << "Channels_1B.count=0\n";
            continue;
        }

        if (line.find("Channels_1B.in_acquisition=") == 0)
        {
            newConfig << "Channels_1B.in_acquisition=0\n";
            continue;
        }

        newConfig << line << "\n";

        if (line.find(";######### CHANNELS GLOBAL CONFIG") == 0)
        {
            newConfig << "\n";

            for (int i = 0; i < gpsCount; ++i)
            {
                const int prnNumber =
                    std::stoi(sats[i].prn.substr(1));

                newConfig << "Channel" << i
                          << ".signal=1C\n";

                newConfig << "Channel" << i
                          << ".satellite=" << prnNumber << "\n";
            }
        }

        if (line.find(";######### ACQUISITION GLOBAL CONFIG") == 0)
        {
            newConfig << "\n";

            for (int i = 0; i < gpsCount; ++i)
            {
                const int center =
                    static_cast<int>(std::round(sats[i].doppler));

                // A wider initial window allows for frequency bias
                // between the SparkFun receiver and RTL-SDR.
                const int window = 2500;

                newConfig << "; Channel " << i
                          << " satellite " << sats[i].prn
                          << " carrierPhase "
                          << sats[i].carrierPhase << "\n";

                newConfig << "Acquisition_1C" << i
                          << ".doppler_min="
                          << center - window << "\n";

                newConfig << "Acquisition_1C" << i
                          << ".doppler_max="
                          << center + window << "\n";

                newConfig << "Acquisition_1C" << i
                          << ".doppler_step=250\n";
            }
        }
    }

    std::cout << "Created auto_top_sats.conf\n";
    std::cout << "GPS satellites: " << gpsCount << "\n";

    return 0;
}