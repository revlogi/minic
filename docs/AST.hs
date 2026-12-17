module AST where

import Data.List.NonEmpty (NonEmpty)

type Name = String

newtype Program = Program (NonEmpty TopLevel)
  deriving (Show, Eq)

data TopLevel
  = Global Decl
  | Function FuncDef
  deriving (Show, Eq)

data FuncDef = FuncDef
  { retType :: FuncType
  , name :: Name
  , params :: [Param]
  , body :: [BlockItem]
  }
  deriving (Show, Eq)

data Param
  = ScalarParam BType Name
  | ArrayParam BType Name [Expr]
  deriving (Show, Eq)

data UnaryOp
  = Pos
  | Neg
  | Not
  deriving (Show, Eq)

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
  deriving (Show, Eq)

data LVal
  = LVal Name [Expr]
  deriving (Show, Eq)

data Expr
  = IntLit String
  | LValExpr LVal
  | Call Name [Expr]
  | Unary UnaryOp Expr
  | Binary BinaryOp Expr Expr
  deriving (Show, Eq)

-- Array initialization
data InitVal
  = InitExpr Expr
  | InitList [InitVal]
  deriving (Show, Eq)

data Stmt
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
