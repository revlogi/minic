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
type Expr = Located ExprKind
type Stmt = Located StmtKind

newtype Program = Program (NonEmpty TopLevel)
  deriving (Show, Eq)

data TopLevel
  = Global Decl
  | Function FuncDef
  deriving (Show, Eq)

data FuncDef = FuncDef
  { retTypeLoc :: SourceLocation
  , retType :: FuncType
  , name :: Name
  , params :: [Param]
  , body :: [BlockItem]
  }
  deriving (Show, Eq)

data Param
  = ScalarParam BType Name
  | ArrayParam BType Name [Expr]
  deriving (Show, Eq)

-- Assignment targets keep their own identifier outside Expr.
data LVal = LVal Name [Expr]
  deriving (Show, Eq)

data UnaryOp = Pos | Neg | Not
  deriving (Show, Eq)

data BinaryOp
  = Add | Sub | Mul | Div | Mod
  | Gt | Lt | Gte | Lte | Eq | Ne
  | And | Or
  deriving (Show, Eq)

-- The enclosing Expr locates the literal, identifier, or operator.
data ExprKind
  = IntLit String
  | LValExpr String [Expr]
  | Call String [Expr]
  | Unary UnaryOp Expr
  | Binary BinaryOp Expr Expr
  deriving (Show, Eq)

-- Array initialization
data InitVal
  = InitExpr Expr
  | InitList [InitVal]
  deriving (Show, Eq)

-- First token of the statement, except assignments point to '='.
data StmtKind
  = Assign LVal Expr
  | ExprStmt (Maybe Expr)
  | Block [BlockItem]
  | If Expr Stmt (Maybe Stmt)
  | While Expr Stmt
  | Break
  | Continue
  | Return (Maybe Expr)
  deriving (Show, Eq)

data BlockItem
  = BlockDecl Decl
  | BlockStmt Stmt
  deriving (Show, Eq)

data Decl
  = ConstDecl BType (NonEmpty (Def InitVal))
  | VarDecl BType (NonEmpty (Def (Maybe InitVal)))
  deriving (Show, Eq)

data Def a = Def
  { var :: Name
  , dims :: [Expr]
  , initializer :: a
  }
  deriving (Show, Eq)

data BType
  = TInt
  deriving (Show, Eq)

data FuncType
  = Void
  | Returns BType
  deriving (Show, Eq)
