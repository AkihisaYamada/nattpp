(rule-remover mono-sum)
(dp-remover sum)
(dp-remover
 (template (cons pos full)
  (cons (max (+ (args + (+ (nullable (car arg))
                           (nullable (ite (var :sort Bool) (cdr arg) (- (cdr arg))))))
                (var :constrain (>= _ 0)))
             0)
        (cond (marked 0)
              (otherwise (+ (args + (+ (nullable (cdr arg)))) var))))
  :order (tp >= =))
 :usable false
 :edge true
)