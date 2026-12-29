import "./crusaderui.css"
import cn from "classnames"
import { Children } from "react"
import { CrusaderPaper } from "./CrusaderPaper"
import type { ICrusaderPaper } from "./CrusaderPaper"

export interface ICrusaderList extends ICrusaderPaper {}

export const CrusaderList = ({ children, className, ...props }: ICrusaderList) => (
    <CrusaderPaper {...props} className={cn("crusader-list", className)}>
        {Children.toArray(children).map((child, index) => (
            <div
                key={index}
                className={cn(
                    "crusader-list-row",
                    index % 2 === 0 ? "crusader-list-row-light" : "crusader-list-row-dark"
                )}
            >
                {child}
            </div>
        ))}
    </CrusaderPaper>
)
