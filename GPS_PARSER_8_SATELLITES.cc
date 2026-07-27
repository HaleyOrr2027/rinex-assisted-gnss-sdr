#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

struct Satellite
{
    std::string prn;
    double carrierPhase = 0.0;
    double doppler = 0.0;
    double snr = 0.0;
};

// Remove spaces from both ends.
std::string trim(const std::string& text)
{
    int first = 0;
    int last = static_cast<int>(text.size()) - 1;

    while (first <= last && std::isspace(static_cast<unsigned char>(text[first])))
    {
        first++;
    }

    while (last >= first && std::isspace(static_cast<unsigned char>(text[last])))
    {
        last--;
    }

    if (first > last)
    {
        return "";
    }

    return text.substr(first, last - first + 1);
}

// Try to turn text into a number.
bool readNumber(std::string text, double& number)
{
    text = trim(text);

    if (text.empty())
    {
        return false;
    }

    // RINEX sometimes uses D instead of E.
    for (int i = 0; i < static_cast<int>(text.size()); i++)
    {
        if (text[i] == 'D' || text[i] == 'd')
        {
            text[i] = 'E';
        }
    }

    try
    {
        number = std::stod(text);
        return std::isfinite(number);
    }
    catch (...)
    {
        return false;
    }
}

// Read one 16-character observation field.
double getObservation(const std::string& data, int index, bool& found)
{
    found = false;

    if (index < 0)
    {
        return 0.0;
    }

    int start = index * 16;

    if (start >= static_cast<int>(data.size()))
    {
        return 0.0;
    }

    std::string field = data.substr(start, 14);
    double value = 0.0;

    if (readNumber(field, value))
    {
        found = true;
        return value;
    }

    return 0.0;
}

// Find the first observation type we can use.
int findObservationType(const std::vector<std::string>& types,
                        const std::vector<std::string>& choices)
{
    // Look for an exact match first.
    for (int choice = 0; choice < static_cast<int>(choices.size()); choice++)
    {
        for (int i = 0; i < static_cast<int>(types.size()); i++)
        {
            if (types[i] == choices[choice])
            {
                return i;
            }
        }
    }

    // Then allow a match such as S1 with S1C.
    for (int choice = 0; choice < static_cast<int>(choices.size()); choice++)
    {
        for (int i = 0; i < static_cast<int>(types.size()); i++)
        {
            if (types[i].find(choices[choice]) == 0)
            {
                return i;
            }
        }
    }

    return -1;
}

// Add G to old GPS satellite names such as 03.
std::string fixRinex2Prn(std::string prn)
{
    prn = trim(prn);

    if (prn.empty())
    {
        return "";
    }

    char system = 'G';
    std::string numberText = prn;

    if (std::isalpha(static_cast<unsigned char>(prn[0])))
    {
        system = std::toupper(static_cast<unsigned char>(prn[0]));
        numberText = prn.substr(1);
    }

    try
    {
        int number = std::stoi(numberText);
        std::ostringstream result;
        result << system << std::setw(2) << std::setfill('0') << number;
        return result.str();
    }
    catch (...)
    {
        return "";
    }
}

bool strongerSignal(const Satellite& first, const Satellite& second)
{
    return first.snr > second.snr;
}

// Save up to eight of the strongest GPS satellites.
void saveTopSatellites(std::vector<Satellite> satellites)
{
    std::vector<Satellite> goodSatellites;

    for (int i = 0; i < static_cast<int>(satellites.size()); i++)
    {
        if (satellites[i].snr > 0.0 &&
            std::isfinite(satellites[i].snr) &&
            std::isfinite(satellites[i].doppler))
        {
            goodSatellites.push_back(satellites[i]);
        }
    }

    std::sort(goodSatellites.begin(), goodSatellites.end(), strongerSignal);

    int count = static_cast<int>(goodSatellites.size());

    if (count > 8)
    {
        count = 8;
    }

    std::ofstream output("top_sats.txt");

    if (!output.is_open())
    {
        throw std::runtime_error("Could not create top_sats.txt");
    }

    for (int i = 0; i < count; i++)
    {
        output << goodSatellites[i].prn << " "
               << std::setprecision(12)
               << goodSatellites[i].carrierPhase << " "
               << goodSatellites[i].doppler << "\n";
    }

    output.close();

    std::cout << "\nSelected top satellites:\n";

    for (int i = 0; i < count; i++)
    {
        std::cout << "  " << goodSatellites[i].prn
                  << "  SNR=" << goodSatellites[i].snr
                  << "  carrier phase=" << goodSatellites[i].carrierPhase
                  << "  Doppler=" << goodSatellites[i].doppler << "\n";
    }

    if (count == 0)
    {
        std::cout << "No GPS satellites with valid SNR and Doppler were found.\n";
    }

    std::cout << "\nSaved top_sats.txt\n";
}

void printTypes(const std::vector<std::string>& types, const std::string& name)
{
    std::cout << name << " observation types:";

    for (int i = 0; i < static_cast<int>(types.size()); i++)
    {
        std::cout << " " << types[i];
    }

    std::cout << "\n";
}

// Read the observation types from a RINEX 2 header.
std::vector<std::string> readRinex2Header(std::ifstream& input)
{
    input.clear();
    input.seekg(0);

    std::string line;
    std::vector<std::string> types;
    int expectedCount = 0;
    bool endFound = false;

    while (std::getline(input, line))
    {
        if (line.find("# / TYPES OF OBSERV") != std::string::npos)
        {
            if (expectedCount == 0)
            {
                expectedCount = std::stoi(trim(line.substr(0, 6)));
            }

            while (static_cast<int>(types.size()) < expectedCount)
            {
                for (int position = 6; position < 60; position += 6)
                {
                    std::string type = trim(line.substr(position, 6));

                    if (!type.empty())
                    {
                        types.push_back(type);
                    }

                    if (static_cast<int>(types.size()) == expectedCount)
                    {
                        break;
                    }
                }

                if (static_cast<int>(types.size()) < expectedCount)
                {
                    if (!std::getline(input, line))
                    {
                        throw std::runtime_error(
                            "The RINEX 2 observation-type list is incomplete.");
                    }
                }
            }
        }

        if (line.find("END OF HEADER") != std::string::npos)
        {
            endFound = true;
            break;
        }
    }

    if (!endFound)
    {
        throw std::runtime_error("The RINEX header has no END OF HEADER line.");
    }

    if (types.empty())
    {
        throw std::runtime_error("No RINEX 2 observation types were found.");
    }

    return types;
}

// Parse a RINEX 2 observation file.
void parseRinex2(std::ifstream& input)
{
    std::vector<std::string> types = readRinex2Header(input);
    printTypes(types, "RINEX 2");

    int carrierIndex = findObservationType(types, {"L1", "L1C", "L1X"});
    int dopplerIndex = findObservationType(types, {"D1", "D1C", "D1X"});
    int snrIndex = findObservationType(types, {"S1", "S1C", "S1X"});

    if (snrIndex < 0)
    {
        throw std::runtime_error(
            "This RINEX 2 file does not contain an S1 signal-strength value.");
    }

    if (dopplerIndex < 0)
    {
        throw std::runtime_error(
            "This RINEX 2 file does not contain a D1 Doppler value.");
    }

    int linesPerSatellite = (static_cast<int>(types.size()) + 4) / 5;

    std::cout << "Carrier index: " << carrierIndex << "\n";
    std::cout << "Doppler index: " << dopplerIndex << "\n";
    std::cout << "SNR index: " << snrIndex << "\n";

    std::vector<Satellite> newestSatellites;
    std::string line;

    // Go through every epoch and keep the newest usable one.
    while (std::getline(input, line))
    {
        if (trim(line).empty() || line.size() < 32)
        {
            continue;
        }

        int epochFlag;
        int satelliteCount;

        try
        {
            epochFlag = std::stoi(trim(line.substr(28, 1)));
            satelliteCount = std::stoi(trim(line.substr(29, 3)));
        }
        catch (...)
        {
            continue;
        }

        // Flags 0 and 1 are normal observation epochs.
        if (epochFlag != 0 && epochFlag != 1)
        {
            for (int i = 0; i < satelliteCount; i++)
            {
                std::getline(input, line);
            }

            continue;
        }

        std::vector<std::string> prns;
        std::string satelliteLine = line;

        // One epoch can use more than one satellite-list line.
        while (static_cast<int>(prns.size()) < satelliteCount)
        {
            for (int position = 32; position < 68; position += 3)
            {
                if (position + 3 > static_cast<int>(satelliteLine.size()))
                {
                    break;
                }

                std::string prn =
                    fixRinex2Prn(satelliteLine.substr(position, 3));

                if (!prn.empty())
                {
                    prns.push_back(prn);
                }

                if (static_cast<int>(prns.size()) == satelliteCount)
                {
                    break;
                }
            }

            if (static_cast<int>(prns.size()) < satelliteCount)
            {
                if (!std::getline(input, satelliteLine))
                {
                    throw std::runtime_error(
                        "The RINEX 2 satellite list ended early.");
                }
            }
        }

        std::vector<Satellite> epochSatellites;

        for (int i = 0; i < satelliteCount; i++)
        {
            std::string observationData;

            for (int row = 0; row < linesPerSatellite; row++)
            {
                if (!std::getline(input, line))
                {
                    throw std::runtime_error(
                        "The RINEX 2 observation data ended early.");
                }

                // Each observation line is 80 characters wide.
                line.resize(80, ' ');
                observationData += line.substr(0, 80);
            }

            if (i >= static_cast<int>(prns.size()) || prns[i][0] != 'G')
            {
                continue;
            }

            bool carrierFound;
            bool dopplerFound;
            bool snrFound;

            Satellite sat;
            sat.prn = prns[i];

            sat.carrierPhase = getObservation(
                observationData, carrierIndex, carrierFound);

            sat.doppler = getObservation(
                observationData, dopplerIndex, dopplerFound);

            sat.snr = getObservation(
                observationData, snrIndex, snrFound);

            if (!snrFound || !dopplerFound || sat.snr <= 0.0)
            {
                continue;
            }

            std::cout << sat.prn
                      << " SNR=" << sat.snr
                      << " Doppler=" << sat.doppler << "\n";

            epochSatellites.push_back(sat);
        }

        if (!epochSatellites.empty())
        {
            newestSatellites = epochSatellites;
        }
    }

    saveTopSatellites(newestSatellites);
}

// Read the observation types from a RINEX 3 header.
std::map<char, std::vector<std::string>> readRinex3Header(
    std::ifstream& input)
{
    input.clear();
    input.seekg(0);

    std::map<char, std::vector<std::string>> allTypes;
    std::string line;
    bool endFound = false;

    while (std::getline(input, line))
    {
        if (line.find("SYS / # / OBS TYPES") != std::string::npos)
        {
            char system = line[0];
            int expectedCount = std::stoi(trim(line.substr(3, 3)));
            std::vector<std::string> types;

            while (static_cast<int>(types.size()) < expectedCount)
            {
                for (int position = 7; position < 60; position += 4)
                {
                    std::string type = trim(line.substr(position, 4));

                    if (!type.empty())
                    {
                        types.push_back(type);
                    }

                    if (static_cast<int>(types.size()) == expectedCount)
                    {
                        break;
                    }
                }

                if (static_cast<int>(types.size()) < expectedCount)
                {
                    if (!std::getline(input, line))
                    {
                        throw std::runtime_error(
                            "The RINEX 3 observation-type list is incomplete.");
                    }
                }
            }

            allTypes[system] = types;
        }

        if (line.find("END OF HEADER") != std::string::npos)
        {
            endFound = true;
            break;
        }
    }

    if (!endFound)
    {
        throw std::runtime_error("The RINEX header has no END OF HEADER line.");
    }

    if (allTypes.empty())
    {
        throw std::runtime_error("No RINEX 3 observation types were found.");
    }

    return allTypes;
}

// Parse a RINEX 3 observation file.
void parseRinex3(std::ifstream& input)
{
    std::map<char, std::vector<std::string>> allTypes =
        readRinex3Header(input);

    if (allTypes.find('G') == allTypes.end())
    {
        throw std::runtime_error("No GPS observation types were found.");
    }

    std::vector<std::string> gpsTypes = allTypes['G'];
    printTypes(gpsTypes, "RINEX 3 GPS");

    int carrierIndex = findObservationType(
        gpsTypes, {"L1C", "L1X", "L1B", "L1A", "L1"});

    int dopplerIndex = findObservationType(
        gpsTypes, {"D1C", "D1X", "D1B", "D1A", "D1"});

    int snrIndex = findObservationType(
        gpsTypes, {"S1C", "S1X", "S1B", "S1A", "S1"});

    if (snrIndex < 0)
    {
        throw std::runtime_error(
            "This RINEX 3 file does not contain an L1 SNR value.");
    }

    if (dopplerIndex < 0)
    {
        throw std::runtime_error(
            "This RINEX 3 file does not contain an L1 Doppler value.");
    }

    std::cout << "Carrier index: " << carrierIndex << "\n";
    std::cout << "Doppler index: " << dopplerIndex << "\n";
    std::cout << "SNR index: " << snrIndex << "\n";

    std::vector<Satellite> newestSatellites;
    std::string line;

    // Go through every epoch and keep the newest usable one.
    while (std::getline(input, line))
    {
        if (line.empty() || line[0] != '>')
        {
            continue;
        }

        std::stringstream epochLine(line);
        char marker;
        int year;
        int month;
        int day;
        int hour;
        int minute;
        double second;
        int epochFlag;
        int satelliteCount;

        epochLine >> marker >> year >> month >> day
                  >> hour >> minute >> second
                  >> epochFlag >> satelliteCount;

        if (!epochLine || (epochFlag != 0 && epochFlag != 1))
        {
            continue;
        }

        std::vector<Satellite> epochSatellites;

        for (int i = 0; i < satelliteCount; i++)
        {
            if (!std::getline(input, line))
            {
                throw std::runtime_error(
                    "The RINEX 3 observation data ended early.");
            }

            if (line.size() < 3)
            {
                continue;
            }

            std::string prn = trim(line.substr(0, 3));

            if (prn.empty())
            {
                continue;
            }

            char system = prn[0];

            if (allTypes.find(system) == allTypes.end())
            {
                continue;
            }

            int observationCount =
                static_cast<int>(allTypes[system].size());

            int neededCharacters = observationCount * 16;
            std::string observationData = line.substr(3);

            // Some files continue a satellite onto another line.
            while (static_cast<int>(observationData.size()) < neededCharacters)
            {
                std::streampos oldPosition = input.tellg();

                if (!std::getline(input, line))
                {
                    break;
                }

                bool continuation = line.size() >= 3 &&
                                    line[0] == ' ' &&
                                    line[1] == ' ' &&
                                    line[2] == ' ';

                if (!continuation)
                {
                    input.clear();
                    input.seekg(oldPosition);
                    break;
                }

                observationData += line.substr(3);
            }

            observationData.resize(neededCharacters, ' ');

            if (system != 'G')
            {
                continue;
            }

            bool carrierFound;
            bool dopplerFound;
            bool snrFound;

            Satellite sat;
            sat.prn = prn;

            sat.carrierPhase = getObservation(
                observationData, carrierIndex, carrierFound);

            sat.doppler = getObservation(
                observationData, dopplerIndex, dopplerFound);

            sat.snr = getObservation(
                observationData, snrIndex, snrFound);

            if (!snrFound || !dopplerFound || sat.snr <= 0.0)
            {
                continue;
            }

            std::cout << sat.prn
                      << " SNR=" << sat.snr
                      << " Doppler=" << sat.doppler << "\n";

            epochSatellites.push_back(sat);
        }

        if (!epochSatellites.empty())
        {
            newestSatellites = epochSatellites;
        }
    }

    saveTopSatellites(newestSatellites);
}

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        std::cout << "Usage:\n";
        std::cout << "  GPS_PARSER.exe <RINEX observation file>\n\n";
        std::cout << "Example:\n";
        std::cout << "  GPS_PARSER.exe \"C:\\path\\to\\observations.26o\"\n";
        return 1;
    }

    std::string filename = argv[1];
    std::ifstream input(filename);

    if (!input.is_open())
    {
        std::cerr << "Could not open " << filename << "\n";
        return 1;
    }

    std::string firstLine;

    if (!std::getline(input, firstLine))
    {
        std::cerr << "The file is empty.\n";
        return 1;
    }

    if (firstLine.find("OBSERVATION") == std::string::npos)
    {
        std::cerr << "This is not a RINEX observation file.\n";
        return 1;
    }

    double version;

    if (!readNumber(firstLine.substr(0, 9), version))
    {
        std::cerr << "Could not read the RINEX version.\n";
        return 1;
    }

    std::cout << "Opened " << filename << "\n";
    std::cout << "RINEX version " << std::fixed
              << std::setprecision(2) << version << "\n";

    try
    {
        if (version >= 3.0 && version < 4.0)
        {
            parseRinex3(input);
        }
        else if (version >= 2.0 && version < 3.0)
        {
            parseRinex2(input);
        }
        else
        {
            std::cerr << "RINEX version " << version
                      << " is not supported.\n";
            return 1;
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << "Parser error: " << error.what() << "\n";
        return 1;
    }

    return 0;
}