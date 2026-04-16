
//=============================//
// ALGEBRAIC + STRENGHT + MULTI//
//=============================//

#include "llvm/IR/LegacyPassManager.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Constants.h"

using namespace llvm;

namespace {

struct LocalOpts : PassInfoMixin<LocalOpts> {

  PreservedAnalyses run(Function &F, FunctionAnalysisManager &) {

    // scorri tutti i basic block della funzione
    for (auto Iter = F.begin(); Iter != F.end(); ++Iter) {
      BasicBlock &B = *Iter;

      // scorri tutte le istruzioni del basic block
      for (auto InstIter = B.begin(); InstIter != B.end(); ++InstIter) {
        Instruction &I = *InstIter;

        // salta se non è una istruzione binaria
        if (!dyn_cast<BinaryOperator>(&I)) continue;

//algebraic

        // controlla se il secondo operando è una costante intera
        if (ConstantInt *C = dyn_cast<ConstantInt>(I.getOperand(1))) {
          // x + 0 non serve, tieni solo x
          if (I.getOpcode() == Instruction::Add && C->getValue() == 0) {
            I.replaceAllUsesWith(I.getOperand(0));
            continue;
          }
          // x * 1 non serve, tieni solo x
          if (I.getOpcode() == Instruction::Mul && C->getValue() == 1) {
            I.replaceAllUsesWith(I.getOperand(0));
            continue;
          }
        }

        // controlla se il primo operando è una costante intera
        if (ConstantInt *C = dyn_cast<ConstantInt>(I.getOperand(0))) {
          // 0 + x non serve, tieni solo x
          if (I.getOpcode() == Instruction::Add && C->getValue() == 0) {
            I.replaceAllUsesWith(I.getOperand(1));
            continue;
          }
          // 1 * x non serve, tieni solo x
          if (I.getOpcode() == Instruction::Mul && C->getValue() == 1) {
            I.replaceAllUsesWith(I.getOperand(1));
            continue;
          }
        }

//strenght

        if (I.getOpcode() == Instruction::Mul) {

          // individua quale operando è la costante e quale è la variabile
          ConstantInt *C = dyn_cast<ConstantInt>(I.getOperand(1));
          Value *X = I.getOperand(0);
          if (!C) {
            C = dyn_cast<ConstantInt>(I.getOperand(0));
            X = I.getOperand(1);
          }

          if (C) {
            int64_t val = C->getValue().getSExtValue();

            // x * 2^k => x << k
            if (val > 1 && (val & (val - 1)) == 0) {
              uint32_t exp = 0;
              while ((1LL << exp) < val) exp++;

              // crea lo shift e inseriscilo dopo l'istruzione corrente
              Instruction *Shl = BinaryOperator::Create(
                  Instruction::Shl, X,
                  ConstantInt::get(C->getType(), exp));
              Shl->insertAfter(&I);
              I.replaceAllUsesWith(Shl);

            // x * (2^k - 1) => (x << k) - x
            } else if (val > 0 && ((val + 1) & val) == 0) {
              uint32_t exp = 0;
              while ((1LL << exp) < val + 1) exp++;

              // crea lo shift
              Instruction *Shl = BinaryOperator::Create(
                  Instruction::Shl, X,
                  ConstantInt::get(C->getType(), exp));
              Shl->insertAfter(&I);

              // crea la sottrazione dopo lo shift
              Instruction *Sub = BinaryOperator::Create(
                  Instruction::Sub, Shl, X);
              Sub->insertAfter(Shl);
              I.replaceAllUsesWith(Sub);
            }
          }
        }

        // y = x / 2^k => y = x >> k
        if (I.getOpcode() == Instruction::SDiv) {

          if (ConstantInt *C = dyn_cast<ConstantInt>(I.getOperand(1))) {
            int64_t val = C->getValue().getSExtValue();

            // controlla se val è una potenza di 2
            if (val > 0 && (val & (val - 1)) == 0) {
              uint32_t exp = 0;
              while ((1LL << exp) < val) exp++;

              // crea lo shift aritmetico e inseriscilo dopo l'istruzione corrente
              Instruction *Shr = BinaryOperator::Create(
                  Instruction::AShr, I.getOperand(0),
                  ConstantInt::get(C->getType(), exp));
              Shr->insertAfter(&I);
              I.replaceAllUsesWith(Shr);
            }
          }
        }

//multi

        // controlla se l'istruzione corrente ha una costante
        if (ConstantInt *C1 = dyn_cast<ConstantInt>(I.getOperand(1))) {

          // scorri tutti gli users di questa istruzione
          for (auto Iter = I.user_begin(); Iter != I.user_end(); ++Iter) {
            Instruction *U = dyn_cast<Instruction>(*Iter);
            if (!U) continue;

            // lo user deve avere una costante a destra
            if (ConstantInt *C2 = dyn_cast<ConstantInt>(U->getOperand(1))) {

              // le costanti devono essere uguali
              if (C1->getValue() == C2->getValue()) {

                // (x + k) - k => x
                if (I.getOpcode() == Instruction::Add &&
                    U->getOpcode() == Instruction::Sub)
                  U->replaceAllUsesWith(I.getOperand(0));

                // (x - k) + k => x
                if (I.getOpcode() == Instruction::Sub &&
                    U->getOpcode() == Instruction::Add)
                  U->replaceAllUsesWith(I.getOperand(0));
              }
            }
          }
        }
      }
    }

    return PreservedAnalyses::all();
  }

  static bool isRequired() { return true; }
};

}

// registra il plugin con il nome "LocalOpts"
llvm::PassPluginLibraryInfo getLocalOptsPluginInfo() {
  return {LLVM_PLUGIN_API_VERSION, "LocalOpts", LLVM_VERSION_STRING,
          [](PassBuilder &PB) {
            PB.registerPipelineParsingCallback(
                [](StringRef Name, FunctionPassManager &FPM,
                   ArrayRef<PassBuilder::PipelineElement>) {
                  // attiva il passo quando viene chiamato con -passes=local-opts
                  if (Name == "local-opts") {
                    FPM.addPass(LocalOpts());
                    return true;
                  }
                  return false;
                });
          }};
}

// punto di ingresso che opt usa per caricare il plugin
extern "C" LLVM_ATTRIBUTE_WEAK ::llvm::PassPluginLibraryInfo
llvmGetPassPluginInfo() {
  return getLocalOptsPluginInfo();
}