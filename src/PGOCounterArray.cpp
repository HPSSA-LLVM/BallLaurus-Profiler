/// This cannot be used since we donot have a set prof intrinsic that takes a pair.
/// Too much risky to do it in profdata.
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/PassManager.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

namespace
{
    class PGOArrayCounterPass : public PassInfoMixin<PGOArrayCounterPass>
    {
    public:
        PreservedAnalyses run(Function &F, FunctionAnalysisManager &)
        {
            LLVMContext &Ctx = F.getContext();
            Module *M = F.getParent();

            // Step 1: Create or find the global string for the function name
            std::string FuncName = "counter_array";
            GlobalVariable *FuncNameGV = createGlobalIntArray(M, Ctx, 1024);

            // Step 2: Assign a hash value for the function
            uint64_t FuncHash = computeHash(FuncName);

            // Step 3: Define the number of counters
            int NumCounters = 1023; // One counter per basic block

            // Step 4: Instrument each basic block
            int CounterIndex = 0;
            for (auto &BB : F)
            {
                // Insert instrumentation at the start of each basic block
                IRBuilder<> Builder(&*BB.getFirstInsertionPt());
                setPGOCounterValue(Builder, FuncNameGV, FuncHash, NumCounters, CounterIndex++, Ctx);

                if (CounterIndex >= NumCounters)
                    CounterIndex = 0;
            }

            return PreservedAnalyses::none();
        }

    private:
        // Helper to create a global string
        GlobalVariable *createGlobalIntArray(Module *M, LLVMContext &Ctx, int ArraySize)
        {
            // Create the type for the array: [ArraySize x i32]
            ArrayType *ArrayTy = ArrayType::get(Type::getInt32Ty(Ctx), ArraySize);

            // Initialize all elements to zero
            Constant *ZeroInit = ConstantAggregateZero::get(ArrayTy);

            // Create the global variable
            GlobalVariable *GV = new GlobalVariable(
                *M, ArrayTy, false, GlobalValue::PrivateLinkage, ZeroInit, "GlobalIntArray");

            // Set alignment for the global variable
            GV->setAlignment(Align(4));

            return GV;
        }

        // Helper to compute a hash for the function name
        uint64_t computeHash(const std::string &Name)
        {
            return static_cast<uint64_t>(std::hash<std::string>{}(Name));
        }

        // Helper to insert PGO instrumentation for a specific counter
        void setPGOCounterValue(IRBuilder<> &Builder, GlobalVariable *FuncNameGV,
                                uint64_t FuncHash, int NumCounters, int CounterIndex,
                                LLVMContext &Ctx)
        {
            errs() << "Counter Index: " << CounterIndex << "NumCounters: " << NumCounters << "\n";

            // Declare the PGO intrinsic
            Function *SetProfValueIntrinsic = Intrinsic::getDeclaration(
                Builder.GetInsertBlock()->getModule(), Intrinsic::instrprof_increment);

            // Create arguments for the intrinsic
            Type *Int8PtrType = PointerType::getUnqual(Type::getInt8Ty(Ctx));
            Value *NamePtr = Builder.CreatePointerCast(FuncNameGV, Int8PtrType);
            Value *Hash = Builder.getInt64(FuncHash);
            Value *NumCountersVal = Builder.getInt32(NumCounters);
            Value *Index = Builder.getInt32(CounterIndex);

            // Insert the call to the intrinsic
            Builder.CreateCall(SetProfValueIntrinsic, {NamePtr, Hash, NumCountersVal, Index});
        }
    };
} // namespace

// Register the pass
extern "C" PassPluginLibraryInfo llvmGetPassPluginInfo()
{
    return {LLVM_PLUGIN_API_VERSION, "PGOArrayCounterPass", LLVM_VERSION_STRING,
            [](PassBuilder &PB)
            {
                PB.registerPipelineParsingCallback(
                    [](StringRef Name, FunctionPassManager &FPM,
                       ArrayRef<PassBuilder::PipelineElement>)
                    {
                        if (Name == "pgo-array-counter")
                        {
                            FPM.addPass(PGOArrayCounterPass());
                            return true;
                        }
                        return false;
                    });
            }};
}