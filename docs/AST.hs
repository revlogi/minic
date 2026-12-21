module AST where

import Data.List.NonEmpty (NonEmpty)

data SourceLocation = SourceLocation
  { offset :: Int
  , line :: Int
  , column :: Int
  }
  deriving (Show, Eq)

data Located a = Located
  { loc :: SourceLocation
  , node :: a
  }
  deriving (Show, Eq)

type Name = Located String
newtype SymbolId = SymbolId Int deriving (Show, Eq)
type Binding = Located SymbolId

type ParsedProgram = Program Name
type ResolvedProgram = Program Binding

-- Only the representation of identifiers changes during resolution.
newtype Program n = Program (NonEmpty (TopLevel n))
  deriving (Show, Eq)

data TopLevel n
  = Global (Decl n)
  | Function (FuncDef n)
  deriving (Show, Eq)

data FuncDef n = FuncDef
  { retTypeLoc :: SourceLocation
  , retType :: FuncType
  , name :: n
  , params :: [Param n]
  , body :: [BlockItem n]
  }
  deriving (Show, Eq)

data Param n
  = ScalarParam BType n
  | ArrayParam BType n [Expr n]
  deriving (Show, Eq)

data LVal n = LVal n [Expr n]
  deriving (Show, Eq)

data UnaryOp = Pos | Neg | Not
  deriving (Show, Eq)

data BinaryOp
  = Add | Sub | Mul | Div | Mod
  | Gt | Lt | Gte | Lte | Eq | Ne
  | And | Or
  deriving (Show, Eq)

type Expr n = Located (ExprKind n)

data ExprKind n
  = IntLit String
  | LValExpr (LVal n)
  | Call n [Expr n]
  | Unary UnaryOp (Expr n)
  | Binary BinaryOp (Expr n) (Expr n)
  deriving (Show, Eq)

data InitVal n
  = InitExpr (Expr n)
  | InitList [InitVal n]
  deriving (Show, Eq)

type Stmt n = Located (StmtKind n)

data StmtKind n
  = Assign (LVal n) (Expr n)
  | ExprStmt (Maybe (Expr n))
  | Block [BlockItem n]
  | If (Expr n) (Stmt n) (Maybe (Stmt n))
  | While (Expr n) (Stmt n)
  | Break
  | Continue
  | Return (Maybe (Expr n))
  deriving (Show, Eq)

data BlockItem n
  = BlockDecl (Decl n)
  | BlockStmt (Stmt n)
  deriving (Show, Eq)

data Decl n
  = ConstDecl BType (NonEmpty (Def n (InitVal n)))
  | VarDecl BType (NonEmpty (Def n (Maybe (InitVal n))))
  deriving (Show, Eq)

data Def n init = Def
  { var :: n
  , dims :: [Expr n]
  , initializer :: init
  }
  deriving (Show, Eq)

data BType = TInt deriving (Show, Eq)

data FuncType = Void | Returns BType deriving (Show, Eq)
