#include "presets/At5pImport.h"

#include "engine/Mixer.h"
#include "engine/Rig.h"
#include "gear/Registry.h"
#include "gear/stomps/DrivePedals.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <vector>

namespace openrig::presets {

using json = nlohmann::json;

namespace {

constexpr int kMaxFileBytes = 8 * 1024 * 1024;
constexpr const char* kEmptySlot = "773b8ea7"; // the model id of an empty slot

// The other program's models and the nearest kind of gear here: {model id,
// its name there, OpenRig's type}. An empty type means there is nothing like
// it here. A model that isn't listed is reported as left out, with its id.
struct UnitMap
{
    const char* guid;
    const char* name;
    const char* type;
};

// Amps: {first eight characters of the model id, the model's name as the
// file's own parameter names spell it}.
struct AmpMap
{
    const char* guid8;
    const char* model;
};

const UnitMap kUnits[] = {
    {"e11b1dc5-1f7d-42ad-af30-0539b3646b3c", "Delay", "delay"},
    {"48e7b721-d57a-4c34-813b-95d8091d5eda", "EchoMan", "delay"},
    {"907ecdf1-15be-4f41-b56d-2705e7bb89ae", "EP Tape Echo", "rack.tapeecho"},
    {"96b57f95-4380-444a-8c0a-fbcc9bef1dd9", "TapDelay", "delay"},
    {"b756e0c1-7685-4b38-bccc-b74c7febd868", "Analog Delay", "delay"},
    {"4468f4f7-0068-4b8b-ac2b-99e13113fe2d", "DDelay", "delay"},
    {"bf72ebc2-a539-4cd2-9204-2d91e9d573df", "Replica", "delay"},
    {"28bb2c33-0bdf-44f7-9274-2eca934cbbff", "SSTE", "rack.tapeecho"},
    {"8bbfc5b9-bf29-4a55-8211-ca21dcfda8bf", "Tape Echo", "rack.tapeecho"},
    {"58dbec22-58e0-464c-8c04-91fb9d9973e2", "BigPig", "fuzz.wall"},
    {"305c9b6b-04cf-4673-b58a-e62afb4fefcb", "Crusher", "rack.crusher"},
    {"5e65abef-82eb-4995-b911-d5eca4f8291e", "Diode Overdrive", "overdrive"},
    {"510f6d25-6ec4-417b-bf58-0f8028209cce", "Distortion", "dist.classic"},
    {"395ed825-f3e8-40c1-8d69-34d8b23c9100", "Feedback", "dist.classic"},
    {"1910832b-2b47-46ff-b14c-46ec168e50e6", "Metal Distortion", "dist.scoop"},
    {"e5c8acd3-3771-4df9-8d2e-ee33c8dd3d21", "Metal Distortion 2", "dist.tight"},
    {"fd627f5e-ba11-4082-b546-a4f0b05985ff", "Overdrive", "overdrive"},
    {"fa1de2e2-102b-4edf-b3b5-23ceaeddedf0", "OverScream", "overdrive"},
    {"9b672f82-2832-4134-8db7-5cb9147c69a3", "PROdrive", "overdrive"},
    {"c8b142b0-4480-4d79-bc5c-f0232440ce05", "The Ambass'dor", "drive.stack"},
    {"1d665fde-1a62-42a1-be6d-bad9bbe5df3d", "SVX-OD", "dist.bass"},
    {"7c499158-084f-49b1-9543-f7e9acc122e0", "OCD", "drive.stack"},
    {"16daf2e6-1c56-4abe-97c9-1fffe2b22bb2", "Power Grid", "overdrive"},
    {"967e57ac-b67d-4b97-942e-aca407e306e0", "OctoBlue", "fuzz.octave"},
    {"1d03a910-c5a3-461e-a43a-485ddf3d84ef", "Moller", "dist.tight"},
    {"e5644c95-e382-4cfe-9c1f-85451017771d", "Mudhoney", "dist.grit"},
    {"67f25e2b-1c3f-40ff-9ad2-635d782416af", "Satch Dist", "dist.classic"},
    {"fc48618d-3dc3-4d3a-9183-fa3362bd277d", "Satch Overdrive", "overdrive"},
    {"be3bb897-6e7d-4d9a-ba58-8a034919dc3b", "Tube Overdrive", "overdrive"},
    {"d36a32bf-200c-4906-93b9-0aa91cd1f579", "AmpLess", "drive.stack"},
    {"dbeca376-df39-45c1-b63e-3ee55b747b00", "VariDiode+", "overdrive"},
    {"8a96f6a6-49af-41fb-ab36-a62a18f17def", "Pinnacle Deluxe", "drive.stack"},
    {"8beec4ce-fb43-4f81-935a-3b5cb3695c8b", "Class Fuzz", "fuzz.round"},
    {"6c3ff0bf-b840-47f3-83d3-66816763097f", "Fuzz Age", "fuzz.round"},
    {"09ac5b94-f238-4e4c-914e-ba7662f280d9", "Fuzz Age 2", "fuzz.round"},
    {"0679dea3-2588-4d9d-8d0d-ef3762f1f478", "FuzzOne", "fuzz.round"},
    {"aa74a915-a1fe-4f54-a8a8-5297c3e09b56", "Octa-V", "fuzz.octave"},
    {"b0f5949f-4825-4202-92a0-c5817f493116", "RightFuzz", "fuzz.wall"},
    {"64e7c1cd-b860-40c7-930b-6d820b1ffa77", "XS Fuzz", "fuzz.torn"},
    {"a58d91b0-d7c5-4d3d-8a9a-5c8b75335502", "Fuzz Wah", "fuzz.round"},
    {"5478981b-b18a-469f-81e7-a3e228cc9d50", "Compressor", "compressor"},
    {"26c75920-d4bf-4e5e-900f-f78c70e06c17", "Dcomp", "compressor"},
    {"8a24aa96-f0ae-4e1c-a534-6671e245a690", "SVX Compressor", "compressor"},
    {"f5edced9-6dfc-4851-8651-f81f5423d210", "Fender Compressor", "compressor"},
    {"77f0f320-cc4e-44be-9ffe-2f0b679434ae", "Booster", "boost.clean"},
    {"382fd7fe-b60f-440b-aed8-3dae6e9e94c6", "Treble Booster", "boost.treble"},
    {"97c9c8d9-2f26-4126-98f7-64fbc60765ca", "Red Special", "boost.treble"},
    {"d3e05ec0-2c7b-498a-adc0-b263e853ad30", "Gate", "gate"},
    {"5aa37004-52de-4846-bb7b-1816d98562de", "Dime Noise Gate", "gate"},
    {"0455f997-43ca-4c9b-9269-286a19d10d48", "Noise Gate", "gate"},
    {"8d7ff76e-9273-46b6-95d5-3d7bd667fff2", "7 Band Graphic", "eq5"},
    {"babadeaf-9c28-4641-8fa9-d7366a3238a2", "10 Band Graphic", "rack.graphic10"},
    {"53d32ff2-4726-40d8-93ef-70f23fd36b73", "6 Band EQ", "eq5"},
    {"07bbabf3-09b7-4042-ad30-5a62ff6b1a0c", "Pre EQ 3", "rack.parametric"},
    {"77a321dd-69e1-4474-be07-d8a97e78bd1f", "Envelope Filter", "envfilter"},
    {"390c602d-5834-417d-bf0c-cafe544c5869", "LFO Filter", "rack.filter"},
    {"327d6d53-b6cb-4d33-bdaf-620fb52c20ec", "Rezo", "rack.filter"},
    {"25425c78-31db-48f4-ad57-09f41e0e1291", "Step Filter", "rack.stepfilter"},
    {"6482748e-9382-4ad6-b284-5c29ee50f2d7", "Wah", "wah"},
    {"2de5239a-78d6-4a01-82e6-2ea3afb60501", "Wah 10", "wah"},
    {"bc86a019-ffd5-4b71-8bfe-5913e3d58d7c", "Wah 46", "wah"},
    {"02cd5797-10d8-4ffa-b4f4-438b93028941", "Wah 47", "wah"},
    {"0332d916-2ab2-4b7d-98c4-73a80a42b3b1", "Nu-Tron III", "envfilter"},
    {"01cadfae-3ced-4ea6-8676-29a7e6c920b2", "Bass Wah", "wah"},
    {"15b140e0-3e02-4adc-a9c4-c652960e60f9", "SVX Envelope Filter", "envfilter"},
    {"590df33c-23a6-4d35-bd49-b5b589ffd248", "Star Gate", "gate"},
    {"23c22c20-42ec-472f-84cf-2ae6b20f6f3b", "May Wah", "wah"},
    {"27cd0940-620d-401c-abe2-c9d541673cf6", "Dime Wah", "wah"},
    {"75f96017-8a09-41fd-9979-75bf8bf81645", "Fender Wah", "wah"},
    {"88863a3a-cfe3-4e86-b735-1303c511bf5f", "WahDist", "wah"},
    {"487cd1a4-834e-45b2-b5be-6a424cc6a123", "Contour Wah", "wah"},
    {"ecc79add-83b7-46ae-896a-3f1c02ece992", "Satch Wah", "wah"},
    {"0ba47121-179c-4d42-bbb6-c3e81bb4f7af", "Seek Wah", "wah"},
    {"1636cd4e-e31f-4817-be9c-244f3dfbe77d", "Power Wah Fuzz", "wah"},
    {"ae6177c2-27c2-4463-a06a-357408bb2082", "Analog Flanger", "flanger"},
    {"bc6a9f33-ac11-41f8-973d-0327d4f3e018", "Chorus", "chorus"},
    {"2a9ef349-fb29-4e66-99a9-cc66d10192cc", "Chorus-1", "chorus"},
    {"8a878202-9126-4d20-8e73-374e178312f4", "Electric Flanger", "flanger"},
    {"7ccf016f-e540-4e46-a124-8f19ce5ab2b1", "Flanger", "flanger"},
    {"4e4d82f9-224a-4ffb-9994-97ef8285c315", "Metal Flanger", "flanger"},
    {"50378f09-a919-4dee-9bbe-c242403a52a2", "Opto Tremolo", "tremolo"},
    {"187eb9ab-7ae6-4797-954b-079de09e26bb", "Tremolo", "tremolo"},
    {"a4ed5e25-707d-40ef-9846-64eeb820aeea", "Phaze Nine", "phaser"},
    {"cc424097-15e5-47d3-abb9-3925073ac22b", "Phazer10", "phaser"},
    {"0ef53d8f-2dd5-4acd-95f8-e8652ae31240", "Small Phazer", "phaser"},
    {"6178531f-d021-43c0-8922-858ffa085746", "Phaser", "phaser"},
    {"92605dfc-4716-49ef-944f-fd8c86d76bb2", "FOX Phaser", "phaser"},
    {"a6d48956-a0e5-4d63-9c22-b5b38604d2a5", "Uni-V", "vibe"},
    {"ed2c3a06-d304-496b-b031-7725a3d27eea", "Analog Chorus", "chorus.analog"},
    {"5f3947b1-6a09-4570-9f9c-1cc53a7fd88f", "X-Chorus", "chorus"},
    {"b1ad4a5d-1ad2-4b32-8532-945b869409e3", "Nirvana", "chorus"},
    {"96ae9a18-1c2b-48cc-843a-851adb43c091", "Shape Shifter", "rack.autopan"},
    {"86875e91-6fbd-4198-a45c-a06119e6a967", "Seek Trem", "tremolo"},
    {"b3703de8-ff21-4f1e-aa89-364eeed3cb57", "Flanger Doubler", "rack.flanger"},
    {"46f09ab5-ffd9-4c5b-8eec-681f880d4530", "Harmonator", "rack.pitch"},
    {"994770ae-ebb4-4ca8-884e-374f88fa3db0", "Octav", "octaver"},
    {"e2b29e5c-33a0-41f0-9d54-dc749d371fe0", "Pitch Shifter", "rack.pitch"},
    {"9b8e89e2-2959-41b2-90eb-dc5de12964d0", "Wharmonator", "bend"},
    {"9afc331b-c0c3-4592-b03f-c97f8d911e34", "SVX-OCT", "octaver"},
    {"84de10c4-22cf-4e69-9c2d-b7fbc7a8cea2", "Satch Octave", "rack.pitch"},
    {"01648ef1-6369-4170-81a3-90dd20451260", "Blender", "overdrive"},
    {"ad9d0a70-7a59-4fef-ace5-c592764e3749", "'63 Reverb", "spring"},
    {"71fe6e6d-5879-42a7-9a31-6093ecee2a1c", "Acoustic Sim", "acoustic"},
    {"de12969a-31cc-4985-b4cf-289d2970823d", "Volume", "volume"},
    {"66410529-1158-4d6e-a33a-474541a64571", "Step Slicer", "rack.gater"},
    {"ca453f6e-7af5-4e90-90df-ff954b17ecc2", "Swell", "swell"},
    {"7b1dc197-a4ac-41cc-8b1e-d8ed4102f432", "SVX Volume", "volume"},
    {"01776ae8-8442-4633-b5f7-6bfdaf423ccb", "Fender Volume", "volume"},
    {"6db46983-d9ff-4ebf-a1eb-d59789bdd501", "X-VIBE", "vibe"},
    {"b0b9f092-704a-4232-bac4-c13b4cda902a", "X-DRIVE", "overdrive"},
    {"3889d7a5-4131-4c1d-b94e-6d37dcedefc4", "X-SPACE", "rack.hall"},
    {"063668e9-2af7-4a21-a554-abb1ff51a913", "X-TIME", "delay"},
    {"a8a839aa-35e1-4fac-8834-a0a1701c63d8", "Tape Echo", "rack.tapeecho"},
    {"1189979a-db5d-4dc1-9228-7bd974d8a8c5", "Digital Delay", "delay"},
    {"6d48d2c6-a3e1-49d3-a5f5-173292c3585f", "Tap Delay", "delay"},
    {"69dc5617-6455-4916-a0d5-a5f5138811b3", "Hall Reverb", "rack.hall"},
    {"8996879a-e9db-4d7e-a2a7-fd6d30c07144", "Inverse Reverb", "rack.reverse"},
    {"5726816c-1af2-41f2-8427-7e045f85c95b", "Plate Reverb", "rack.plate"},
    {"0755ca4e-ebb0-4507-a4e5-b5412667f9b2", "Room Reverb", "rack.room"},
    {"1520c0ae-a27f-4b36-a73f-942f9cd3e262", "Shimmer Reverb", "rack.shimmer"},
    {"59ab0817-b168-4bdc-b837-e3cba1efb2dd", "Digital Reverb", "rack.hall"},
    {"ae881acd-227c-418e-a0b4-8463ef2b6461", "Model 670", "rack.varimu"},
    {"205ef910-f937-4d2b-a02f-a8483a3339a4", "Saturator-X", "rack.saturator"},
    {"5550afaf-263b-458b-98ef-4db90bb2f219", "Vintage EQ1-A", "rack.programeq"},
    {"719106ad-5c84-4f94-a9db-eb3264281314", "White 2A", "rack.opto"},
    {"aecfbde7-4f23-44ca-9f58-b0a110f0ea7a", "Black 76", "rack.fet"},
    {"b66b51c2-d9a3-4909-b7e0-cd1e51636e97", "GraphicEQ", "rack.graphic10"},
    {"fe891a4f-6098-423d-b8dd-3213373b990c", "Stereo Enhancer", "rack.enhancer"},
    {"99c5d753-57e3-40a4-9612-04623ac61289", "Rotary Speaker", "rack.rotary"},
    {"d0211742-18e6-4fdb-9efa-3d72e4ae515b", "Tube Compressor", "rack.varimu"},
    {"9f1147a6-302f-48f3-a5bc-26cc5d399a8b", "Parametric EQ 3", "rack.parametric"},
    {"845b672b-255f-4edf-9e67-68b607dcf63a", "Pitch Shifter", "rack.pitch"},
    {"4b91de5f-73c6-46d2-957b-6b9451abf050", "Step Slicer", "rack.gater"},
    {"e2e5495c-5ac3-405f-9fdd-b73670d413c0", "Rezo", "rack.filter"},
    {"647b8569-e3b4-48c3-b8a1-37c5f920e3f6", "Harmonator", "rack.pitch"},
    {"02df7fb2-5418-46f2-8c80-7283a3871551", "AM Modulator", "rack.modulator"},
    {"db51c05e-fc56-4347-81c4-be74dd9ec22e", "AutoPan", "rack.autopan"},
    {"a7e2c155-6af8-40d5-8914-8446c46790b2", "Filter Formant", "rack.formant"},
    {"96ee1a4f-4090-4870-bd1a-1c3d908c3e63", "Filter Phaser", "rack.phaser"},
    {"91caea60-f052-477a-b0d7-8b5520050813", "FM Modulator", "rack.modulator"},
    {"95c36693-f913-4fc5-b60f-6b1732103cee", "Tape Cassette", "rack.cassette"},
    {"ec1212e3-d949-4d91-a1dd-4bb6803f8432", "EQ PG", "rack.graphic10"},
    {"7511f3f3-cac1-476f-a1da-089556f62f58", "Parametric EQ", "rack.parametric"},
    {"fa35cf20-ec32-4482-963c-87b5534a3e08", "Filter-C", "rack.filter"},
    {"f58b7298-6321-4cd9-814d-42116a056352", "Filter-M", "rack.filter"},
    {"198e9bca-4466-4bc5-be66-dfbca98c8db0", "Filter-O", "rack.filter"},
    {"1877f1c9-002a-4c05-9433-31f05c864430", "Filter-R", "rack.filter"},
    {"179cdb9f-d2bf-4ee4-9172-94f2dc57a724", "EQ-81", "rack.console"},
    {"02643125-de84-4c94-b214-4d300652332b", "Analog Chorus", "rack.ensemble"},
    {"1edbb450-d048-11dc-95ff-0800200c9a66", "Digital Chorus", "rack.ensemble"},
    {"c11388bb-6326-4766-a440-ea9fa3f82425", "Digital Flanger", "rack.flanger"},
    {"1e27e673-20fe-474e-a438-d85a9bc566b4", "Swell", "swell"},
    {"fb5d2469-05f6-4a44-9576-41ae232c9385", "Step Filter", "rack.stepfilter"},
    {"b592ab1d-0de9-4814-8d7c-9d96ffe558db", "Oil Can Delay", "echo.oil"},
};

const AmpMap kAmps[] = {
    {"ecb60014", "360Bass"},
    {"f2190a68", "53Bassman"},
    {"4af9d89a", "AmericanLeadMark3"},
    {"71a76a9f", "AmericanTubeClean"},
    {"82972243", "AmericanTubeClean2"},
    {"ff274db4", "AmpegB15"},
    {"f1d8d4c0", "AmpegBA500"},
    {"862b5977", "AmpegSVT4Pro"},
    {"52f28b23", "AmpegSVTClassic"},
    {"2aa0f50f", "AmpegSVTVR"},
    {"0265b273", "AmpegV4B"},
    {"31040aa1", "AmpScholtzRockmanX100"},
    {"e3d7fcaa", "AmpVoxAC30BrianMay"},
    {"3fcc8ad1", "Bassman"},
    {"5d235e0d", "BritishCopper30TB"},
    {"533d3c6c", "BritishTB30"},
    {"fb5fc82f", "BritishTubeLead1"},
    {"3930eb8b", "BritSilver"},
    {"d9aa41f9", "CaliforniaTweed"},
    {"5558e374", "CarvinV3M"},
    {"5f4f50a1", "Champ57"},
    {"016a8c2a", "Champion"},
    {"cfa6b70c", "Darrell100"},
    {"ebecb740", "Deacy"},
    {"d4d5b530", "Deluxe57"},
    {"89b3caab", "DeluxeReverb"},
    {"abdcae70", "DrZMaz18"},
    {"cc59b472", "DrZZWreck"},
    {"c936fc9c", "ENGLE650"},
    {"88d927a0", "ENGLPowerball"},
    {"a0fa7c56", "Fender57CustomChamp"},
    {"bf860ad9", "Fender57CustomDeluxe"},
    {"4c9e667b", "Fender57CustomTwin"},
    {"d3c791b9", "Fender65CustomSuperReverb"},
    {"9e6f407a", "FenderBassman300"},
    {"6f1c22b5", "FenderCustomBandmaster"},
    {"6c421302", "FenderCustomPro"},
    {"d0546d04", "FenderProJunior"},
    {"84f03443", "FenderShowman"},
    {"95b9bc84", "FenderTwinReverbBright"},
    {"4b13e59f", "German34"},
    {"26fbbf20", "HiAmp"},
    {"8fe96936", "JCM800AT4"},
    {"cbf3c00f", "JCM900"},
    {"913db945", "JetCity100"},
    {"55078333", "JetCity20"},
    {"a913acaa", "Leslie3300"},
    {"6c4fc562", "LeslieG37"},
    {"c13004d2", "LeslieModel122"},
    {"3f4b67ce", "LeslieModel122A"},
    {"2e94cff0", "LeslieModel147"},
    {"2ea3ecfb", "MarshallAFD100"},
    {"155f0121", "MarshallJCMSlash"},
    {"7788f707", "MarshallJTM45"},
    {"d089ef66", "MarshallJTM45MkII"},
    {"57c43635", "MarshallJVMSatriani"},
    {"75ad4a0e", "MesaDualRectifier"},
    {"6e5c01fe", "MesaMarkIICPlus"},
    {"6ec4bf7a", "MesaMarkIII"},
    {"1fbf7d6e", "MesaMarkIV"},
    {"d31154a9", "MesaMarkV"},
    {"a91067a3", "MesaMKIIIClean"},
    {"1284c9cc", "MesaTA30"},
    {"2ed4e896", "MesaTripleCrown"},
    {"c85e5dc4", "MesaTripleRectifier"},
    {"15761216", "MetalCleanT"},
    {"907be0ce", "MetalHead"},
    {"9400d18f", "MetalLeadT"},
    {"dcc7c825", "MetalLeadV"},
    {"bca11751", "ModernTubeLead"},
    {"18f9d728", "NewYorkB750"},
    {"dfb00647", "OrangeAD200"},
    {"dd7b0e06", "OrangeAD30"},
    {"3c25674f", "OrangeDualTerror"},
    {"6e8690b3", "OrangeOR120"},
    {"827aedfb", "OrangeOR50"},
    {"e6151532", "OrangeRockerverb50"},
    {"e3260631", "OrangeThunderverb200"},
    {"99e446c7", "OrangeTinyTerror"},
    {"1e170e52", "Peavey5150Satriani"},
    {"2a1f483c", "Princeton"},
    {"e1eed2cf", "RedPig"},
    {"ac08939a", "RolandJazzAmp120"},
    {"f24511a1", "SilverPlate50"},
    {"a2f18e96", "Silvertone1484"},
    {"4a22ac9f", "SoldanoSLO100"},
    {"ad4ea282", "SolidStateBassPre"},
    {"300ed819", "Sunn1200"},
    {"f4b89ab3", "Supersonic"},
    {"f058124b", "THDBiAmp"},
    {"bd903ed7", "TubeVintageCombo"},
    {"b3869f27", "TwinAmp"},
    {"185e9cde", "VHandcraft4"},
    {"dffa559d", "VibroKing"},
    {"f0951b1e", "VibroVerb"},
    {"ca4587b9", "VintageB"},
    {"1b5961b1", "VintageMetalLead"},
};

std::string lower(std::string s)
{
    for (auto& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

const UnitMap* findUnit(const std::string& guid)
{
    for (const auto& u : kUnits)
        if (guid == u.guid)
            return &u;
    return nullptr;
}

// Which of OpenRig's amps a model is nearest to, from its name. Empty
// if the name says nothing.
std::string ampCharacter(const std::string& model)
{
    const auto name = lower(model);
    const auto has = [&](const std::vector<const char*>& words) {
        return std::any_of(words.begin(), words.end(),
                           [&](const char* w) { return name.find(w) != std::string::npos; });
    };
    // First match wins, so the particular comes before the general.
    static const std::pair<const char*, std::vector<const char*>> kinds[] = {
        {"amp.undertow", {"b15"}},
        {"amp.groundswell", {"svtclassic", "svtvr", "v4b", "sunn", "ad200"}},
        {"amp.longwave", {"bassman300", "ba500", "svt4pro", "360bass", "b750", "newyork", "solidstatebass"}},
        {"amp.deepwell", {"ampeg", "svt", "svx", "combo150mb"}},
        {"amp.glasswing", {"jazz", "roland"}},
        {"amp.clearwater", {"clean"}},
        {"amp.blackthorn", {"rectifier"}},
        {"amp.evensong", {"triplecrown", "supersonic", "carvin", "rockerverb"}},
        {"amp.sawtooth", {"engl", "metal", "diezel", "vhandcraft", "darrell", "dime"}},
        {"amp.ironclad", {"5150", "archon", "silverplate", "moderntube", "thunderverb"}},
        {"amp.stormglass", {"soldano", "slo100", "mark", "americanlead", "rockman"}},
        {"amp.nightjar", {"jvm", "afd", "slash", "jcm900", "jetcity"}},
        {"amp.redline", {"friedman", "jubilee", "britsilver", "ecstasy", "german34"}},
        {"amp.chimewood", {"vox", "ac30", "copper", "tb30", "ta30", "drz", "maz", "zwreck"}},
        {"amp.foxglove", {"hiamp"}},
        {"amp.rustwater", {"orange", "or120", "or50", "ad30", "terror"}},
        {"amp.littleember", {"deacy", "champ", "projunior", "silvertone"}},
        {"amp.amberline", {"jcm800", "marshall", "jtm", "jmp", "brit", "redpig", "major", "thd", "vintagecombo"}},
        {"amp.silverbell", {"twin", "showman"}},
        {"amp.bramble", {"tweed", "deluxe57", "57custom", "bassman", "bandmaster"}},
        {"amp.hearthlight", {"princeton", "custompro", "vibroking"}},
        {"amp.clearwater", {"fender", "deluxe", "vibro", "superreverb", "leslie", "vintageb", "flexi"}},
    };
    for (const auto& [type, words] : kinds)
        if (has(words))
            return type;
    return {};
}

// "MesaDualRectifier" as words.
std::string spaced(const std::string& model)
{
    std::string in =
        model.rfind("Amp", 0) == 0 && model.size() > 3 && std::isupper(static_cast<unsigned char>(model[3]))
            ? model.substr(3)
            : model;
    std::string out;
    for (std::size_t i = 0; i < in.size(); ++i)
    {
        const auto at = [&](std::size_t n) {
            return n < in.size() ? static_cast<unsigned char>(in[n]) : static_cast<unsigned char>(' ');
        };
        // A new word starts at a capital after a small letter, and at a capitalised word after a number.
        if (i > 0 && std::isupper(at(i)) != 0 &&
            (std::islower(at(i - 1)) != 0 || (std::isdigit(at(i - 1)) != 0 && std::islower(at(i + 1)) != 0)))
            out += ' ';
        out += in[i];
    }
    return out;
}

// A setting that is a plain number ("-6 dB" and "Vibrato" are not).
bool number(const juce::XmlElement& e, const juce::String& name, double& value)
{
    if (!e.hasAttribute(name))
        return false;
    const auto text = e.getStringAttribute(name).trim();
    if (text.isEmpty() || !text.containsOnly("0123456789.-+eE") || !text.containsAnyOf("0123456789"))
        return false;
    value = text.getDoubleValue();
    return std::isfinite(value);
}

// Settings carried across where the two controls are the same thing.
enum class As {
    Knob,    // a 0-10 knob to a 0-10 knob: out of range means it isn't one, so it is left
    Unit,    // the same unit on both sides (ms, Hz, dB, %, semitones): clamped to OpenRig's range
    GainToDb // a gain factor there, decibels here
};

struct Carry
{
    const char* to;
    std::vector<const char*> from; // the first one the unit has wins
    As as = As::Knob;
    const char* only = nullptr; // model ids (first eight characters) it holds for; null means any
};

const std::vector<Carry>& carriesFor(const std::string& type)
{
    static const char* reverbs = "59ab0817,69dc5617,5726816c,0755ca4e,1520c0ae,8996879a";
    static const char* graphics = "babadeaf,ec1212e3";
    static const std::vector<Carry> reverb = {{"mix", {"Mix"}, As::Unit, reverbs}};
    static const std::map<std::string, std::vector<Carry>> byType = {
        // A clean boost's Gain is not a drive amount, so those two are left alone.
        {"overdrive",
         {{"drive",
           {"Drive", "Gain", "Dist", "Distortion", "Fuzz", "Sustain"},
           As::Knob,
           "58dbec22,5e65abef,510f6d25,1910832b,e5c8acd3,fd627f5e,fa1de2e2,9b672f82,c8b142b0,7c499158,67f25e2b,"
           "fc48618d,be3bb897,d36a32bf,dbeca376,8a96f6a6,"
           "8beec4ce,6c3ff0bf,09ac5b94,aa74a915,64e7c1cd,a58d91b0,01648ef1,84de10c4"},
          {"tone", {"Tone"}}}},
        {"compressor", {{"sustain", {"Sensitivity", "Sustain"}}}},
        {"gate",
         {{"threshold", {"Threshold"}, As::GainToDb, "0455f997"},
          {"release", {"Release"}, As::Unit, "0455f997"},
          {"range", {"Depth"}, As::Unit, "0455f997"}}},
        {"wah", {{"pedal", {"Wah"}, As::Unit}}},
        {"chorus", {{"depth", {"Depth"}}}},
        {"rack.ensemble", {{"depth", {"Depth"}, As::Unit, "1edbb450"}, {"mix", {"Mix"}, As::Unit, "1edbb450"}}},
        {"rack.flanger", {{"depth", {"Depth"}, As::Unit, "c11388bb"}, {"mix", {"Mix"}, As::Unit, "c11388bb"}}},
        {"delay",
         {{"time", {"DelayTime", "Delay"}, As::Unit, "1189979a,e11b1dc5,48e7b721,4468f4f7"},
          {"feedback", {"Feedback"}, As::Unit, "1189979a,e11b1dc5,48e7b721"},
          {"mix", {"Mix"}, As::Unit, "1189979a"}}},
        {"rack.tapeecho", {{"time", {"Time", "Delay"}, As::Unit, "a8a839aa,8bbfc5b9,28bb2c33,907ecdf1"}}},
        {"rack.graphic10",
         {{"band1", {"Band31", "Gain31Hz"}, As::Unit, graphics},
          {"band2", {"Band62", "Gain63Hz"}, As::Unit, graphics},
          {"band3", {"Band125", "Gain125Hz"}, As::Unit, graphics},
          {"band4", {"Band250", "Gain250Hz"}, As::Unit, graphics},
          {"band5", {"Band500", "Gain500Hz"}, As::Unit, graphics},
          {"band6", {"Band1000", "Gain1kHz"}, As::Unit, graphics},
          {"band7", {"Band2000", "Gain2kHz"}, As::Unit, graphics},
          {"band8", {"Band4000", "Gain4kHz"}, As::Unit, graphics},
          {"band9", {"Band8000", "Gain8kHz"}, As::Unit, graphics},
          {"band10", {"Band16000", "Gain16kHz"}, As::Unit, graphics}}},
        {"reverb", reverb},
        {"rack.hall", reverb},
        {"rack.plate", reverb},
        {"rack.room", reverb},
        {"rack.shimmer", reverb},
        {"rack.reverse", reverb},
        {"rack.pitch", {{"shift", {"Coarse"}, As::Unit, "845b672b,e2b29e5c"}, {"mix", {"Mix"}, As::Unit, "845b672b"}}},
        {"rack.opto", {{"peakReduction", {"PealReduction", "PeakReduction"}, As::Unit, "719106ad"}}},
    };
    static const std::vector<Carry> none;
    // Every drive pedal here has the overdrive's Drive and Tone.
    const auto it = byType.find(gear::isDrivePedal(type) ? "overdrive" : type);
    return it == byType.end() ? none : it->second;
}

bool isTime(const char* param) { return std::strcmp(param, "time") == 0; }

struct Unit
{
    std::string guid;
    std::string name; // as the report shows it
    const UnitMap* map = nullptr;
    bool on = true;
    const juce::XmlElement* slot = nullptr;
};

std::string listed(const std::vector<std::string>& names)
{
    return names.size() > 6 ? std::to_string(names.size()) + " settings" : joined(names);
}

double gainToDb(double gain) { return gain > 1.0e-6 ? 20.0 * std::log10(gain) : -120.0; }

// The two parametric EQs keep each band as frequency, gain and Q. OpenRig's
// has two such bands (its low and high bands are shelves), so a band goes
// into whichever of the two reaches its frequency; the rest are counted.
void carryEqBands(const Unit& u, json& params, std::vector<std::string>& carried, int& dropped)
{
    struct Band
    {
        const char *freq, *gain, *q;
        bool gainIsFactor;
    };
    static const Band three[] = {{"BassFreq", "BassGain", "BassQ", true},
                                 {"MidFreq", "MidGain", "MidQ", true},
                                 {"HighFreq", "HighGain", "HighQ", true}};
    static const Band two[] = {{"Freq1", "Gain1", "Q1", false}, {"Freq2", "Gain2", "Q2", false}};
    const bool isThree = u.guid.rfind("9f1147a6", 0) == 0;
    if (!isThree && u.guid.rfind("7511f3f3", 0) != 0)
        return;
    struct Target
    {
        const char *freq, *gain, *q, *name;
        double low, high;
        bool used;
    };
    Target targets[] = {{"mid1Freq", "mid1Gain", "mid1Q", "Lo-Mid band", 100.0, 2000.0, false},
                        {"mid2Freq", "mid2Gain", "mid2Q", "Hi-Mid band", 500.0, 8000.0, false}};
    const Band* bands = isThree ? three : two;
    const int count = isThree ? 3 : 2;
    for (int i = 0; i < count; ++i)
    {
        double f = 0.0, g = 0.0, q = 0.0;
        if (!number(*u.slot, bands[i].freq, f) || !number(*u.slot, bands[i].gain, g) || !number(*u.slot, bands[i].q, q))
            continue;
        const double db = bands[i].gainIsFactor ? gainToDb(g) : g;
        if (std::abs(db) < 0.05)
            continue; // a flat band does nothing either way
        bool placed = false;
        for (auto& t : targets)
            if (!t.used && f >= t.low && f <= t.high)
            {
                params[t.freq] = f;
                params[t.gain] = std::clamp(db, -15.0, 15.0);
                params[t.q] = std::clamp(q, 0.3, 6.0);
                carried.push_back(t.name);
                t.used = placed = true;
                break;
            }
        if (!placed)
            ++dropped;
    }
}

// One OpenRig block with the settings that carry over. `carried` gets their
// names as OpenRig shows them; `synced` is set if a delay time was left
// because the unit follows the tempo instead.
json makeBlock(const Unit& u, const std::string& type, std::vector<std::string>& carried, bool& synced, int& dropped)
{
    json block{{"type", type}, {"bypass", !u.on}, {"params", json::object()}};
    if (u.slot == nullptr)
        return block;
    if (type == "rack.parametric")
    {
        carryEqBands(u, block["params"], carried, dropped);
        return block;
    }
    const auto& carries = carriesFor(type);
    if (carries.empty())
        return block;
    const auto made = gear::Registry::instance().create(type, {});
    if (made == nullptr)
        return block;
    const auto& set = made->params();
    const auto id8 = u.guid.substr(0, 8);
    double sync = 0.0;
    const bool followsTempo = number(*u.slot, "BPMSync", sync) && sync >= 0.5;
    for (const auto& carry : carries)
    {
        if (carry.only != nullptr && std::strstr(carry.only, id8.c_str()) == nullptr)
            continue;
        for (const auto* name : carry.from)
        {
            double v = 0.0;
            if (!number(*u.slot, name, v))
                continue;
            if (isTime(carry.to) && followsTempo)
            {
                synced = true;
                break;
            }
            if (carry.as == As::GainToDb)
                v = gainToDb(v);
            for (int i = 0; i < set.size(); ++i)
            {
                const auto& spec = set.spec(i);
                if (spec.id != carry.to)
                    continue;
                if (carry.as == As::Knob && (v < spec.min || v > spec.max))
                    break;
                block["params"][carry.to] = spec.clamp(static_cast<float>(v));
                carried.push_back(spec.name);
                break;
            }
            break;
        }
    }
    return block;
}

// ------------------------------------------------------------------- amps

struct Amp
{
    std::string source; // as the report shows it
    std::string type;
    bool known = true;
    json block;
    std::vector<std::string> carried;
};

Amp readAmp(const juce::XmlElement& section)
{
    Amp amp;
    const auto guid = section.getStringAttribute("Model").toLowerCase().toStdString();
    const auto* settings = section.getChildByName("Amp");

    // The model's name: from the table, or else from the file itself, where
    // most amps' settings are written "Knob_ModelName".
    std::string model;
    for (const auto& a : kAmps)
        if (guid.rfind(a.guid8, 0) == 0)
            model = a.model;
    std::string suffix; // what the file's own settings call it, which isn't always the table's spelling
    if (settings != nullptr)
    {
        std::map<std::string, int> endings;
        for (int i = 0; i < settings->getNumAttributes(); ++i)
        {
            const auto name = settings->getAttributeName(i);
            if (name.contains("_"))
                ++endings[name.fromLastOccurrenceOf("_", false, false).toStdString()];
        }
        int best = 0;
        for (const auto& [ending, count] : endings)
            if (count > best && count * 2 > settings->getNumAttributes())
            {
                best = count;
                suffix = ending;
            }
    }
    if (model.empty())
        model = suffix;
    amp.type = ampCharacter(model);
    amp.known = !amp.type.empty();
    if (!amp.known)
        amp.type = "amp.amberline";
    amp.source = model.empty() ? "Amp (model " + guid.substr(0, 8) + ")" : spaced(model);

    const double off = section.getDoubleAttribute("Bypass", 0.0);
    amp.block = json{{"type", amp.type}, {"bypass", off >= 0.5}, {"params", json::object()}};
    if (settings == nullptr)
        return amp;

    // Knob name -> value, without the model's name. An amp with channels
    // writes each channel's knobs as "Channel_Knob" and names the one in use.
    std::map<std::string, double> knobs;
    const auto ending = "_" + lower(suffix);
    for (int i = 0; i < settings->getNumAttributes(); ++i)
    {
        auto name = lower(settings->getAttributeName(i).toStdString());
        if (!suffix.empty() && name.size() > ending.size() &&
            name.compare(name.size() - ending.size(), ending.size(), ending) == 0)
            name.erase(name.size() - ending.size());
        if (name.rfind("ampflexi", 0) == 0)
            name.erase(0, 8);
        double v = 0.0;
        if (number(*settings, settings->getAttributeName(i), v))
            knobs[name] = v;
    }
    std::string channel;
    for (int i = 0; i < settings->getNumAttributes(); ++i)
        if (lower(settings->getAttributeName(i).toStdString()).rfind("mode", 0) == 0)
            channel = lower(settings->getAttributeValue(i).toStdString()) + "_";
    const auto find = [&](std::initializer_list<const char*> names, double& value) {
        for (const auto* n : names)
            for (const auto& key : {channel + n, std::string(n)})
                if (const auto it = knobs.find(key); it != knobs.end())
                {
                    value = it->second;
                    return true;
                }
        return false;
    };
    const auto made = gear::Registry::instance().create(amp.type, {});
    const auto put = [&](const char* to, double v) {
        if (made == nullptr || !(v >= 0.0 && v <= 10.0))
            return; // not a 0-10 knob
        const auto& set = made->params();
        for (int i = 0; i < set.size(); ++i)
            if (set.spec(i).id == to)
            {
                amp.block["params"][to] = set.spec(i).clamp(static_cast<float>(v));
                amp.carried.push_back(set.spec(i).name);
            }
    };
    double gain = 0.0, master = 0.0, volume = 0.0, v = 0.0;
    const bool hasGain = find({"gain", "preamp", "drive", "pregain", "distortion"}, gain);
    const bool hasMaster = find({"master", "mastervolume"}, master);
    const bool hasVolume = find({"volume", "volume1", "normalvol"}, volume);
    // An amp with no gain knob is driven by its volume.
    if (hasGain)
        put("gain", gain);
    else if (hasVolume)
        put("gain", volume);
    if (find({"bass"}, v))
        put("bass", v);
    if (find({"middle", "mid", "midrange", "midlevel"}, v))
        put("middle", v);
    if (find({"treble"}, v))
        put("treble", v);
    if (find({"presence"}, v))
        put("presence", v);
    if (hasMaster)
        put("master", master);
    else if (hasGain && hasVolume)
        put("master", volume);
    return amp;
}

std::string defaultCabOf(const std::string& ampType)
{
    std::string cab = "cab.vintage412";
    if (const auto* info = gear::Registry::instance().find(ampType))
        if (const auto made = info->make({}))
        {
            json traits = json::object();
            made->describe(traits);
            cab = traits.value("defaultCab", cab);
        }
    return cab;
}

// ----------------------------------------------------------------- layout

struct Layout
{
    engine::ChainType type;
    int paths;
    // {section in the file, zone here}, in the order the signal meets them.
    std::vector<std::pair<const char*, const char*>> effects;
};

bool layoutFor(const std::string& chain, Layout& out)
{
    using T = engine::ChainType;
    if (chain == "Chain11")
        out = {T::Single,
               1,
               {{"StompA1", "pre"},
                {"StompB1", "pre"},
                {"RackDI", "di"},
                {"LoopFxA", "b0.loop"},
                {"RackA", "b0.post"},
                {"RackMaster", "master"}}};
    // One amp into two cabs, each with its own rack: here, one cab and both racks after it.
    else if (chain == "Chain11Split")
        out = {T::Single,
               1,
               {{"StompA1", "pre"},
                {"StompB1", "pre"},
                {"RackDI", "di"},
                {"LoopFxA", "b0.loop"},
                {"RackA", "b0.post"},
                {"RackB", "b0.post"},
                {"RackMaster", "master"}}};
    else if (chain == "Chain12")
        out = {T::Split2,
               2,
               {{"StompA1", "pre"},
                {"RackDI", "di"},
                {"StompStereo", "split"},
                {"StompB1", "b0.pre"},
                {"LoopFxA", "b0.loop"},
                {"RackA", "b0.post"},
                {"StompB2", "b1.pre"},
                {"LoopFxB", "b1.loop"},
                {"RackB", "b1.post"},
                {"RackMaster", "master"}}};
    else if (chain == "Chain13")
        out = {T::Split3,
               3,
               {{"StompA1", "pre"},
                {"StompStereo", "split"},
                {"StompB1", "b0.pre"},
                {"LoopFxA", "b0.loop"},
                {"RackA", "b0.post"},
                {"StompB2", "b1.pre"},
                {"LoopFxB", "b1.loop"},
                {"RackB", "b1.post"},
                {"StompB3", "b2.pre"},
                {"LoopFxC", "b2.loop"},
                {"RackC", "b2.post"},
                {"RackMaster", "master"}}};
    else if (chain == "Chain22")
        out = {T::Parallel,
               2,
               {{"StompA1", "inL"},
                {"StompA2", "inR"},
                {"StompStereo", "split"},
                {"StompB1", "b0.pre"},
                {"LoopFxA", "b0.loop"},
                {"RackA", "b0.post"},
                {"StompB2", "b1.pre"},
                {"LoopFxB", "b1.loop"},
                {"RackB", "b1.post"},
                {"RackMaster", "master"}}};
    else
        return false;
    return true;
}

// The units in a section's slots, in order, empty slots left out.
std::vector<Unit> unitsOf(const juce::XmlElement& section)
{
    std::vector<Unit> units;
    const bool sectionOn =
        section.getDoubleAttribute("Bypass", 0.0) < 0.5 && section.getDoubleAttribute("Mute", 0.0) < 0.5;
    for (int i = 0; i < 16; ++i)
    {
        const auto key = "Stomp" + juce::String(i);
        if (!section.hasAttribute(key))
            break;
        Unit u;
        u.guid = section.getStringAttribute(key).trim().toLowerCase().toStdString();
        if (u.guid.empty() || u.guid.rfind(kEmptySlot, 0) == 0)
            continue;
        u.slot = section.getChildByName("Slot" + juce::String(i));
        u.map = findUnit(u.guid);
        u.name = u.map != nullptr ? u.map->name : "Unknown unit";
        u.on = sectionOn && (u.slot == nullptr || u.slot->getDoubleAttribute("Bypass", 0.0) < 0.5);
        units.push_back(std::move(u));
    }
    return units;
}

} // namespace

// ------------------------------------------------------------------ public

bool at5pToRig(const juce::String& xml, ImportedPreset& out, std::string& error)
{
    using K = ImportLine::Kind;
    static const char* unreadable = "This isn't an AmpliTube 5 preset OpenRig can read.";
    // No document types or entities: a preset has no use for them.
    if (xml.contains("<!DOCTYPE") || xml.contains("<!ENTITY"))
    {
        error = unreadable;
        return false;
    }
    const auto root = juce::parseXML(xml);
    const auto* chain = root != nullptr && root->hasTagName("Preset") ? root->getChildByName("Chain") : nullptr;
    if (chain == nullptr)
    {
        error = unreadable;
        return false;
    }
    if (root->getStringAttribute("Format") != "at5p")
    {
        error = "This preset is in the layout of an earlier AmpliTube, which OpenRig doesn't read.";
        return false;
    }
    const auto chainName = chain->getStringAttribute("Preset").toStdString();
    Layout layout;
    if (!layoutFor(chainName, layout))
    {
        error = "This preset uses a chain layout OpenRig doesn't know (" + chainName.substr(0, 40) + ").";
        return false;
    }

    ImportReport report;
    json zones = json::object();
    std::map<std::string, int> capacity;
    for (const auto& z : engine::Rig::zonesFor(layout.type))
        capacity[z.id] = z.capacity;
    const auto hasRoom = [&](const std::string& zone) {
        const auto cap = capacity.find(zone);
        const auto it = zones.find(zone);
        return cap != capacity.end() && static_cast<int>(it == zones.end() ? 0 : it->size()) < cap->second;
    };
    const auto add = [&](const std::string& zone, json block) {
        if (!zones.contains(zone))
            zones[zone] = json::array();
        zones[zone].push_back(std::move(block));
    };
    const auto label = [&](int path) {
        return layout.paths > 1 ? "Path " + std::string(1, static_cast<char>('A' + path)) + ": " : std::string();
    };
    const auto pathOf = [](const std::string& zone) {
        return zone.size() > 2 && zone[0] == 'b' && zone[2] == '.' ? zone[1] - '0' : -1;
    };

    // The effects, section by section.
    std::vector<std::string> usedSections;
    for (const auto& [sectionName, zoneName] : layout.effects)
    {
        usedSections.emplace_back(sectionName);
        const auto* section = root->getChildByName(sectionName);
        if (section == nullptr)
            continue;
        const std::string zone = zoneName;
        const auto where = pathOf(zone) >= 0 ? label(pathOf(zone)) : std::string();
        for (const auto& u : unitsOf(*section))
        {
            const auto off = u.on ? "" : " (off, as in the file)";
            const auto skipped = [&](const std::string& why) {
                report.lines.emplace_back(K::Skipped, u.name, where + why);
                report.lines.back().on(where).detail = why;
            };
            if (u.map == nullptr)
                skipped("OpenRig doesn't know this model yet (id " + u.guid.substr(0, 8) + ")");
            else if (capacity.find(zone) == capacity.end())
                skipped("OpenRig has no place for it in this layout");
            else if (!hasRoom(zone))
                skipped("that part of OpenRig's chain is full");
            else
            {
                std::vector<std::string> carried;
                bool synced = false;
                int dropped = 0;
                add(zone, makeBlock(u, u.map->type, carried, synced, dropped));
                std::string text =
                    where + "became OpenRig's " + gearName(u.map->type) +
                    (carried.empty() ? ", at OpenRig's default settings" : "; carried over: " + listed(carried));
                std::vector<std::string> missed;
                if (synced)
                {
                    text += "; its time follows the tempo in the file, so set it here";
                    missed.emplace_back("its time follows the tempo in the file, so set it here");
                }
                if (dropped > 0)
                {
                    const auto bands = std::to_string(dropped) + (dropped == 1 ? " band is" : " bands are") +
                                       " outside what OpenRig's EQ reaches";
                    text += "; " + bands;
                    missed.push_back(bands);
                }
                report.lines.emplace_back(K::Substituted, u.name, text + off);
                report.lines.back().on(where, !u.on).to(gearName(u.map->type)).settings(carried, missed);
            }
        }
    }

    // An amp and a cab on each path.
    json mixer = json::object();
    const auto* studio = root->getChildByName("Studio");
    for (int p = 0; p < layout.paths; ++p)
    {
        const std::string letter(1, static_cast<char>('A' + p));
        const std::string branch = "b" + std::to_string(p);
        const auto* ampSection = root->getChildByName("Amp" + juce::String(letter));
        const auto* cabSection = root->getChildByName("Cab" + juce::String(letter));
        usedSections.push_back("Amp" + letter);
        usedSections.push_back("Cab" + letter);
        std::string ampType;
        bool muted = false;
        if (ampSection != nullptr && ampSection->hasAttribute("Model"))
        {
            auto amp = readAmp(*ampSection);
            ampType = amp.type;
            muted = ampSection->getDoubleAttribute("Mute", 0.0) >= 0.5;
            const bool on = !amp.block.value("bypass", false);
            add(branch + ".amp", std::move(amp.block));
            report.lines.push_back(
                {K::Substituted, amp.source,
                 label(p) +
                     (amp.known ? "became OpenRig's " + gearName(ampType) + ", its nearest kind of amp"
                                : "OpenRig doesn't know this amp, so " + gearName(ampType) + " stands in for it") +
                     (amp.carried.empty() ? ", at its default settings" : "; carried over: " + listed(amp.carried)) +
                     (on ? "" : " (off, as in the file)")});
            report.lines.back()
                .on(label(p), !on)
                .to(gearName(ampType), amp.known ? "the nearest kind of amp"
                                                 : "OpenRig doesn't know this amp, so this one stands in for it")
                .settings(amp.carried);
        }
        if (cabSection != nullptr && cabSection->hasAttribute("CabModel"))
        {
            const auto cab = defaultCabOf(ampType.empty() ? "amp.amberline" : ampType);
            const bool on = cabSection->getDoubleAttribute("Bypass", 0.0) < 0.5;
            muted = muted || cabSection->getDoubleAttribute("Mute", 0.0) >= 0.5;
            add(branch + ".cab", json{{"type", cab}, {"bypass", !on}, {"params", json::object()}});
            report.lines.push_back({K::Substituted, "Cab " + letter,
                                    label(p) + "became OpenRig's " + gearName(cab) +
                                        (ampType.empty() ? "" : ", the cab it pairs with " + gearName(ampType)) +
                                        "; its cabinets, speakers and microphones don't exist here" +
                                        (on ? "" : " (off, as in the file)")});
            report.lines.back()
                .on(label(p), !on)
                .to(gearName(cab),
                    (ampType.empty() ? std::string() : "the cab that pairs with " + gearName(ampType) + "; ") +
                        "the file's cabinets, speakers and microphones don't exist here");
        }
        // Each path's fader in the other program's mixer: decibels, a pan
        // from 0 (left) to 1 (right), and a mute.
        if (layout.paths > 1 && studio != nullptr)
        {
            const auto bus = "Cab" + juce::String(p + 1) + "_Bus_";
            const std::string key = engine::MixerBlock::channelKey(p);
            double v = 0.0;
            if (number(*studio, bus + "Level", v))
                mixer[key + ".level"] = std::clamp(v, static_cast<double>(engine::MixerBlock::minLevelDb), 12.0);
            if (number(*studio, bus + "Pan", v))
                mixer[key + ".pan"] = std::clamp(v, 0.0, 1.0) * 200.0 - 100.0;
            if (number(*studio, bus + "Mute", v))
                muted = muted || v >= 0.5;
            mixer[key + ".mute"] = muted;
        }
    }
    if (!mixer.empty())
    {
        report.lines.push_back({K::Carried, "Mixer", "each path's level, pan and mute are as in the file"});
        report.lines.back().to("Mixer", "each path's level, pan and mute");
    }

    // What the layout doesn't use can still hold units from an earlier one.
    int stray = 0;
    std::string strayIn;
    for (const auto* section : root->getChildIterator())
    {
        const auto tag = section->getTagName().toStdString();
        if (std::find(usedSections.begin(), usedSections.end(), tag) != usedSections.end())
            continue;
        if (const auto n = static_cast<int>(unitsOf(*section).size()); n > 0)
        {
            stray += n;
            strayIn += (strayIn.empty() ? "" : ", ") + tag;
        }
    }
    if (stray > 0)
        report.lines.push_back({K::Note, "",
                                std::to_string(stray) + (stray == 1 ? " unit sits" : " units sit") +
                                    " in a part of the chain this layout doesn't use (" + strayIn + ") and " +
                                    (stray == 1 ? "was" : "were") + " left out."});
    if (chainName == "Chain11Split")
        report.lines.push_back(
            {K::Note, "", "The file runs its amp into two cabs. OpenRig rebuilt it with the first."});
    double di = 1.0;
    if (studio != nullptr && number(*studio, "DI_Mute", di) && di < 0.5)
        report.lines.push_back({K::Note, "",
                                "The file also mixes in the guitar's direct signal. Switch on the DI channel in "
                                "OpenRig's mixer for that."});

    const bool anything = std::any_of(report.lines.begin(), report.lines.end(), [](const ImportLine& l) {
        return l.kind == K::Substituted;
    });
    if (!anything)
    {
        error = "Nothing in this preset could be translated to OpenRig's gear.";
        return false;
    }
    report.lines.push_back({K::Note, "",
                            "A setting is carried over where the control is the same thing in the same unit (a time, a "
                            "level in dB, a 0-10 knob). The rest "
                            "are at OpenRig's defaults."});
    // Rendered, three in ten of 586 real presets came out over full scale: an amp's gain and master at the file's
    // positions are louder here than there.
    report.lines.push_back({K::Note, "",
                            "Check the output level before playing loud: the same knob positions can be much louder "
                            "here than in the original."});
    report.lines.push_back({K::Note, "",
                            "This is the same kind of rig in the same order, built from OpenRig's own gear. It won't "
                            "sound the same as the original: adjust it by ear."});

    json rig{{"chainType", engine::chainTypeName(layout.type)}, {"zones", std::move(zones)}};
    if (!mixer.empty())
        rig["mixer"] = {{"params", std::move(mixer)}};
    out.rig = std::move(rig);
    out.info = {};
    out.info.description = "Imported from an AmpliTube 5 preset and rebuilt from OpenRig's gear.";
    out.info.tags = {"Imported"};
    out.report = std::move(report);
    return true;
}

bool importAt5p(const juce::File& file, ImportedPreset& out, std::string& error)
{
    error.clear();
    if (!file.existsAsFile() || file.getSize() > kMaxFileBytes)
    {
        error = "The preset file couldn't be read";
        return false;
    }
    juce::MemoryBlock bytes;
    if (!file.loadFileAsData(bytes) || !juce::CharPointer_UTF8::isValidString(static_cast<const char*>(bytes.getData()),
                                                                              static_cast<int>(bytes.getSize())))
    {
        error = "This isn't an AmpliTube 5 preset OpenRig can read.";
        return false;
    }
    if (!at5pToRig(juce::String::fromUTF8(static_cast<const char*>(bytes.getData()), static_cast<int>(bytes.getSize())),
                   out, error))
        return false;
    out.info.name = file.getFileNameWithoutExtension().toStdString();
    out.report.name = out.info.name;
    return true;
}

} // namespace openrig::presets
