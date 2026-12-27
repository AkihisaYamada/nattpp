(rule-remover mono-sum)
(dp-remover sum)
(dp-remover
 (template (cons pos pos)
  (cons (+ (args + (car arg)) (var :constrain (>= _ 0)))
        (+ (args + (+ (nullable (car arg)) (nullable (cdr arg)))) (var :constrain (>= _ 0))))
  :order (lex >= >=))
 :edge true)