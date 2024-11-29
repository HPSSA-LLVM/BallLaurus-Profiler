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
    class PGOInstrumentationPass : public PassInfoMixin<PGOInstrumentationPass>
    {
    public:
        PreservedAnalyses run(Function &F, FunctionAnalysisManager &)
        {
            LLVMContext &Ctx = F.getContext();
            Module *M = F.getParent();

            // Create or find the global counters
            GlobalVariable *AddCounter = createGlobalCounter(M, "add_instr_counter");

            bool Modified = false;

            // Instrument add instructions and function calls
            for (auto &BB : F)
            {
                for (auto &Inst : BB)
                {
                    if (auto *BinOp = dyn_cast<BinaryOperator>(&Inst))
                    {
                        if (BinOp->getOpcode() == Instruction::Add)
                        {
                            insertPGOInstrumentation(&Inst, AddCounter, Ctx);
                            Modified = true;
                        }
                    }
                }
            }

            return Modified ? PreservedAnalyses::none() : PreservedAnalyses::all();
        }

    private:
        // Helper function to create or find a global counter
        GlobalVariable *createGlobalCounter(Module *M, StringRef Name)
        {
            if (auto *GV = M->getNamedGlobal(Name))
                return GV;

            LLVMContext &Ctx = M->getContext();
            auto *Int64Ty = Type::getInt64Ty(Ctx);
            auto *Zero = ConstantInt::get(Int64Ty, 0);
            return new GlobalVariable(*M, Int64Ty, false, GlobalValue::ExternalLinkage, Zero, Name);
        }

        // Helper function to insert PGO instrumentation
        void insertPGOInstrumentation(Instruction *InsertBefore, GlobalVariable *Counter, LLVMContext &Ctx)
        {
            IRBuilder<> Builder(InsertBefore);

            // Load the counter value
            auto *Load = Builder.CreateLoad(Type::getInt64Ty(Ctx), Counter);

            // Increment the counter
            auto *Incremented = Builder.CreateAdd(Load, ConstantInt::get(Type::getInt64Ty(Ctx), 1));

            // Store the incremented value back
            Builder.CreateStore(Incremented, Counter);

            // Instrument with PGO intrinsic
            if (InsertBefore->getModule() != nullptr)
            {
                auto *InstrProfIncrement = Intrinsic::getDeclaration(
                    InsertBefore->getModule(), Intrinsic::instrprof_increment);

                // Create arguments for the intrinsic
                auto *Name = Builder.CreateGlobalStringPtr(Counter->getName(), "counter_name");
                auto *Hash = Builder.getInt64(0x12345678ABCDEF); // Example hash value
                auto *NumCounters = Builder.getInt32(1);         // Total number of counters
                auto *Index = Builder.getInt32(0);               // Index of the counter

                // Call the intrinsic
                Builder.CreateCall(
                    InstrProfIncrement,
                    {Name, Hash, NumCounters, Index});
            }
            else
            {
                errs() << "No Module Found\n";
            }
        }
    };
} // namespace

// Register the pass
extern "C" PassPluginLibraryInfo llvmGetPassPluginInfo()
{
    return {LLVM_PLUGIN_API_VERSION, "PGOInstrumentationPass", LLVM_VERSION_STRING,
            [](PassBuilder &PB)
            {
                PB.registerPipelineParsingCallback(
                    [](StringRef Name, FunctionPassManager &FPM,
                       ArrayRef<PassBuilder::PipelineElement>)
                    {
                        if (Name == "pgo-instrument")
                        {
                            FPM.addPass(PGOInstrumentationPass());
                            return true;
                        }
                        return false;
                    });
            }};
}