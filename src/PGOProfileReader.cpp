#include "llvm/IR/Function.h"
#include "llvm/IR/PassManager.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/ProfileData/InstrProfReader.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/Support/Error.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Support/MemoryBuffer.h"

using namespace llvm;
using namespace std;
// Define a global command-line option for the profile data file
static cl::opt<std::string> ProfDataFile(
    "profdata", cl::desc("Specify the profile data file"), cl::value_desc("filename"));

namespace
{
    class ProfileReaderPass : public PassInfoMixin<ProfileReaderPass>
    {
    public:
        PreservedAnalyses run(Function &F, FunctionAnalysisManager &)
        {
            // Load the profile data into a MemoryBuffer
            auto BufferOrErr = MemoryBuffer::getFile(ProfDataFile);
            if (!BufferOrErr)
            {
                errs() << "Error: Unable to open profile data file: " << ProfDataFile << "\n";
                return PreservedAnalyses::all();
            }
            // Move the buffer out of the ErrorOr
            std::unique_ptr<MemoryBuffer> Buffer = std::move(*BufferOrErr);

            // Create the profile data reader using the MemoryBuffer
            auto ReaderOrErr = InstrProfReader::create(std::move(Buffer));
            if (!ReaderOrErr)
            {
                logAllUnhandledErrors(ReaderOrErr.takeError(), errs(), "Error reading profile data: ");
                return PreservedAnalyses::all();
            }
            std::unique_ptr<InstrProfReader> Reader = std::move(*ReaderOrErr);

            // Iterate over the records in the profile data
            bool Found = false;
            for (const auto &Record : *Reader)
            {
                if (Record.Name == F.getName())
                {
                    outs() << "Function: " << Record.Name << "\n";
                    for (size_t I = 0; I < Record.Counts.size(); ++I)
                    {
                        outs() << "  Counter " << I << ": " << Record.Counts[I] << "\n";
                    }
                    Found = true;
                }
            }

            if (!Found)
            {
                outs() << "Function: " << F.getName() << " has no profiling data.\n";
            }

            return PreservedAnalyses::all();
        }
    };
} // namespace

// Register the pass with the LLVM Pass Manager
extern "C" PassPluginLibraryInfo llvmGetPassPluginInfo()
{
    return {LLVM_PLUGIN_API_VERSION, "ProfileReaderPass", LLVM_VERSION_STRING,
            [](PassBuilder &PB)
            {
                PB.registerPipelineParsingCallback(
                    [](StringRef Name, FunctionPassManager &FPM,
                       ArrayRef<PassBuilder::PipelineElement>)
                    {
                        if (Name == "profile-reader")
                        {
                            FPM.addPass(ProfileReaderPass());
                            return true;
                        }
                        return false;
                    });
            }};
}
