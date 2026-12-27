(dp-remover
 (template (cons pos full)
  (cons (max (+ (args + (+ (nullable (car arg))
                           (nullable (ite (var :sort Bool) (cdr arg) (- (cdr arg))))))
                var)
             0)
        (cond (marked 0)
              (otherwise (+ (args + (+ (nullable (ite (var :sort Bool) (cdr arg) (- (cdr arg)))))) var))))
  :order (tp >= =))
 :usable false
 :edge true
)