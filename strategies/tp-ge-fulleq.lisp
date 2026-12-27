(dp-remover
 (template (cons pos full)
  (cons (cond (arity 0 (var :constrain (>= _ 0)))
              (otherwise (max (+ (args + (+ (nullable (car arg))
                                            (nullable (ite (var :sort Bool) (cdr arg) (- (cdr arg))))))
                                 var)
                              0)))
        (cond (marked 0)
              (otherwise (+ (args + (+ (nullable (ite (var :sort Bool) (cdr arg) (- (cdr arg)))))) var))))
  :order (tp >= =))
 :usable false
 :edge true
)