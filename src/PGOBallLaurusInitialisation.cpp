#include "llvm/Analysis/CFG.h"
#include "llvm/Analysis/DomTreeUpdater.h"
#include "llvm/Analysis/PostDominators.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/InstrTypes.h"
#include "llvm/IR/Instruction.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/NoFolder.h"
#include "llvm/IR/PassManager.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Transforms/Utils/BasicBlockUtils.h"

// only needed for printing
#include <assert.h>
#include <iostream>
#include <bits/stdc++.h>

using namespace llvm;
using namespace std;

namespace {

struct ModifyBuildCFG : public PassInfoMixin<ModifyBuildCFG> {

  PreservedAnalyses run(Function &F, FunctionAnalysisManager &FAM) {
    if (F.getName() != "main")
      return PreservedAnalyses::all();

    // // What precursors/pre-passes are needed. Define.
    // LoopInfo &getLI = FAM.getResult<llvm::LoopAnalysis>(F);
    // DominatorTree &DT = FAM.getResult<DominatorTreeAnalysis>(F);
    // PostDominatorTree &PDT = FAM.getResult<PostDominatorTreeAnalysis>(F);

    // /**
    //  * @brief Loop Info Analysis
    //  */
    // if (getLI.empty())
    //   std::cout << "No Loops ! \n\n";
    // else
    //   getLI.print(errs());

    // /**
    //  * @brief Print Dominator Tree to llvm::errs()
    //  */
    // DT.print(errs());

    // What we intend do do in the pass starts here.
    
    LLVMContext &Ctx = F.getContext();


    map<BasicBlock*,int> numpaths;
    map<pair<BasicBlock*, BasicBlock*>,int> val;
    
    map<BasicBlock*, vector<BasicBlock*>> adj;


    ReversePostOrderTraversal<Function *> RPOT1(&F);
    //reverse(RPOT1.begin(), RPOT1.end());

    for (auto *BB : RPOT1) {
      //errs() << "\t\tBasic Block : " << BB->getName().str() <<"\n";

      numpaths[BB] = 0;
      vector<BasicBlock*> temp;

      for (BasicBlock *nextBB : successors(BB)) {
        val[{BB, nextBB}] = 0;
        temp.push_back(nextBB);
      }

      adj[BB] = temp;

    }



    reverse(RPOT1.begin(), RPOT1.end());

    for(auto *BB : RPOT1){

      if(adj[BB].size() == 0){
        numpaths[BB] = 1;
      }

      else{
        numpaths[BB] = 0;
        for(auto nextBB : adj[BB]){
          val[{BB, nextBB}] = numpaths[BB];
          numpaths[BB] += numpaths[nextBB];
        }
      }

    }

    errs() << "\n";
    errs() << "\n";

    for(auto& it : val){
      errs() << (it.first).first->getName().str() <<"    "<<(it.first).second->getName().str()<<"    "<<(it.second)<<"\n";

    }

    errs() << "\n";
    errs() << "\n";





    // Preserve previous analysis in the pass. Like Dominator information.
    // THe pass we made does not modify that.
    return PreservedAnalyses::none();
  }
};
} // namespace








// Registering the pass.
extern "C" ::llvm::PassPluginLibraryInfo LLVM_ATTRIBUTE_WEAK
llvmGetPassPluginInfo() {
  return {LLVM_PLUGIN_API_VERSION, "ModifyBuildCFG", "v0.1",
          [](PassBuilder &PB) {
            PB.registerPipelineParsingCallback(
                [](StringRef Name, FunctionPassManager &FPM,
                   ArrayRef<PassBuilder::PipelineElement>) {
                  if (Name == "numpath") {
                    FPM.addPass(ModifyBuildCFG());
                    return true;
                  }
                  return false;
                });
          }};

          
}
