{-# LANGUAGE DataKinds #-}
{-# LANGUAGE TypeFamilies #-}

module AST where

import Data.Int (Int32)
import Data.List.NonEmpty (NonEmpty)

data SourceLocation = SourceLocation
  { offset :: Int,
    line :: Int,
    column :: Int
  }

data Located a = Located
  { loc :: SourceLocation,
    node :: a
  }

type Name = Located String

newtype SymbolId = SymbolId Int

type Binding = Located SymbolId

-- Trees That Grow: index the tree by pass, and vary only the fields
-- that change. Resolution preserves the location of each occurrence.
data Pass = Parsed | Resolved | Typed

type family XName (p :: Pass) where
  XName 'Parsed = Name
  XName 'Resolved = Binding
  XName 'Typed = Binding

type family XIntLit (p :: Pass) where
  XIntLit 'Parsed = String
  XIntLit 'Resolved = String
  XIntLit 'Typed = Int32

type family XExpr (p :: Pass) where
  XExpr 'Parsed = ()
  XExpr 'Resolved = ()
  XExpr 'Typed = Type

-- Replace required constant expressions with their values, rather than
-- caching a possible constant value on every expression.
type family XDim (p :: Pass) where
  XDim 'Parsed = Expr 'Parsed
  XDim 'Resolved = Expr 'Resolved
  XDim 'Typed = Int32

type family XConstInit (p :: Pass) where
  XConstInit 'Parsed = InitVal 'Parsed
  XConstInit 'Resolved = InitVal 'Resolved
  XConstInit 'Typed = ConstValue

type ParsedProgram = Program 'Parsed

type ResolvedProgram = Program 'Resolved

type TypedProgram = Program 'Typed

newtype Program (p :: Pass) = Program (NonEmpty (TopLevel p))

-- Global initializers must be constant. Nothing denotes implicit zero initialization.
data TopLevel p
  = GlobalConst BType (NonEmpty (Def p (XConstInit p)))
  | GlobalVar BType (NonEmpty (Def p (Maybe (XConstInit p))))
  | Function (FuncDef p)

data FuncDef p = FuncDef
  { retTypeLoc :: SourceLocation,
    retType :: FuncType,
    name :: XName p,
    params :: [Param p],
    body :: [BlockItem p]
  }

data Param p
  = ScalarParam BType (XName p)
  | ArrayParam BType (XName p) [XDim p]

data LVal p = LVal (XName p) [Expr p]

data UnaryOp = Pos | Neg | Not

data BinaryOp
  = Add
  | Sub
  | Mul
  | Div
  | Mod
  | Gt
  | Lt
  | Gte
  | Lte
  | Eq
  | Ne
  | And
  | Or

data Expr p = Expr
  { exprLoc :: SourceLocation,
    exprType :: XExpr p,
    exprKind :: ExprKind p
  }

data ExprKind p
  = IntLit (XIntLit p)
  | LValExpr (LVal p)
  | Call (XName p) [Expr p]
  | Unary UnaryOp (Expr p)
  | Binary BinaryOp (Expr p) (Expr p)

data InitVal p
  = InitExpr (Expr p)
  | InitList [InitVal p]

type Stmt p = Located (StmtKind p)

data StmtKind p
  = Assign (LVal p) (Expr p)
  | ExprStmt (Maybe (Expr p))
  | Block [BlockItem p]
  | If (Expr p) (Stmt p) (Maybe (Stmt p))
  | While (Expr p) (Stmt p)
  | Break
  | Continue
  | Return (Maybe (Expr p))

data BlockItem p
  = BlockDecl (Decl p)
  | BlockStmt (Stmt p)

data Decl p
  = ConstDecl BType (NonEmpty (Def p (XConstInit p)))
  | VarDecl BType (NonEmpty (Def p (Maybe (InitVal p))))

data Def p init = Def
  { var :: XName p,
    dims :: [XDim p],
    initializer :: init
  }

data BType = TInt

data FuncType = Void | Returns BType

-- Semantic types, distinct from the syntax of declarations above.
data Type
  = IntType
  | VoidType
  | ArrayType Int32 Type
  | PointerType Type
  | FunctionType [Type] Type

data ConstValue
  = ConstInt Int32
  | ConstArray [Int32]  -- Row-major order; dimensions are stored separately.
