(dp-remover
 (template (cons pos (cons pos pos))
  (cons (+ (args + (car arg)) (var :constrain (>= _ 0)))
        (cons (+ (args + (+ (nullable (car arg)) (nullable (cdar arg)) (nullable (cddr arg))))
                 (var :constrain (>= _ 0)))
              (cond (marked 0)
                    (otherwise (+ (args + (+ (nullable (car arg)) (nullable (cdar arg)) (nullable (cddr arg))))
                                  (var :constrain (>= _ 0)))))))
  :order (lex >= (tp >= >=))))